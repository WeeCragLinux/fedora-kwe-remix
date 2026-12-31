#!/bin/bash
# Fetch and verify inputs for ISO builds and signed update releases.
# Runs inside the devbox distrobox. Only writes under build/cache/.
set -euo pipefail

if [ ! -e /run/.containerenv ] || [ ! -e /etc/fedora-kwe-remix-devbox ]; then
    echo "ERROR: fetch-inputs.sh must run inside the devbox distrobox." >&2
    exit 1
fi

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
CACHE="$ROOT/build/cache"
ISO_DIR="$CACHE/iso"
ISO_NAME="Fedora-Everything-netinst-x86_64-45-1.4.iso"
ISO_URL="https://download.fedoraproject.org/pub/fedora/linux/releases/45/Everything/x86_64/iso/$ISO_NAME"
CHECKSUM_URL="https://download.fedoraproject.org/pub/fedora/linux/releases/45/Everything/x86_64/iso/Fedora-Everything-45-1.4-x86_64-CHECKSUM"
CHECKSUM_FILE="$ISO_DIR/Fedora-Everything-45-1.4-x86_64-CHECKSUM"

mkdir -p "$ISO_DIR" "$CACHE/copr-rpms" "$CACHE/bin"

# 1. Fedora 45 Everything netinstall base (optional for update-only builds).
if [ "${KWE_FETCH_BASE_ISO:-1}" != "0" ]; then
    if [ ! -f "$ISO_DIR/$ISO_NAME" ] || [ ! -f "$CHECKSUM_FILE" ]; then
        curl -fsSL -o "$CHECKSUM_FILE" "$CHECKSUM_URL"
        curl -fsSL -o "$ISO_DIR/$ISO_NAME.part" "$ISO_URL"
        mv "$ISO_DIR/$ISO_NAME.part" "$ISO_DIR/$ISO_NAME"
    fi
    expected_iso=$(grep -F "SHA256 ($ISO_NAME)" "$CHECKSUM_FILE" | awk '{print $4}')
    actual_iso=$(sha256sum "$ISO_DIR/$ISO_NAME" | awk '{print $1}')
    if [ -z "$expected_iso" ] || [ "$expected_iso" != "$actual_iso" ]; then
        echo "ERROR: base ISO checksum mismatch" >&2
        exit 1
    fi
    echo "base ISO OK: $actual_iso"
else
    echo "skipping base ISO fetch (KWE_FETCH_BASE_ISO=0)"
fi

# 2. Third-party RPMs embedded in the local ISO repository / update assets.
# KWE System Loadout is built from this repo and replaces upstream LGL
# System Loadout.
if [ "$(id -u)" -eq 0 ] && [ -f "$ROOT/packages/fedora-kwe-remix-release/RPM-GPG-KEY-theblackdon-kwee" ]; then
    rpm --import "$ROOT/packages/fedora-kwe-remix-release/RPM-GPG-KEY-theblackdon-kwee" || true
fi
if ! dnf repolist --enabled 2>/dev/null | grep -q "theblackdon/kwee"; then
    dnf -y copr enable theblackdon/kwee
fi
tmp_rpms=$(mktemp -d "$CACHE/copr-rpms.tmp.XXXXXX")
trap 'rm -rf "$tmp_rpms"' EXIT
dnf -y download --arch=x86_64 --destdir "$tmp_rpms" \
    kineticwe kineticwe-greeter kineticwe-noctalia xdg-desktop-portal-kwe
rm -f "$CACHE"/copr-rpms/*.rpm
mv "$tmp_rpms"/*.rpm "$CACHE/copr-rpms/"
rmdir "$tmp_rpms"
trap - EXIT
echo "third-party RPMs:"
for rpm in "$CACHE"/copr-rpms/*.rpm; do
    printf '  %s\n' "$(basename "$rpm")"
done

# 3. Cosign binary used by fetch-ogc-rpms.py. The helper checks its pinned
# SHA-256; fetch it here too so the cache is complete before OGC verification.
COSIGN="$CACHE/bin/cosign"
COSIGN_URL="https://github.com/sigstore/cosign/releases/download/v3.1.7/cosign-linux-amd64"
if [ ! -x "$COSIGN" ]; then
    curl -fsSL -o "$COSIGN.part" "$COSIGN_URL"
    mv "$COSIGN.part" "$COSIGN"
    chmod 0755 "$COSIGN"
fi
echo "cosign: $(sha256sum "$COSIGN" | awk '{print $1}')"

# 4. Verify and download the Universal Blue-signed OGC Fedora kernel artifact,
# then cache the four kernel RPMs that build-ogc-rpms.sh repackages as
# kernel-ogc*. Image/signature and certificate checks are performed by
# fetch-ogc-rpms.py.
python3 "$ROOT/scripts/fetch-ogc-rpms.py" --root "$ROOT"
