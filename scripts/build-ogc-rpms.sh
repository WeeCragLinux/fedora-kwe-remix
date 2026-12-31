#!/bin/bash
# Repackage the cached, verified OGC Fedora kernel RPMs as the uniquely named
# kernel-ogc package family. Runs inside the devbox distrobox.
set -euo pipefail

if [ ! -e /run/.containerenv ] || [ ! -e /etc/fedora-kwe-remix-devbox ]; then
    echo "ERROR: build-ogc-rpms.sh must run inside the devbox distrobox." >&2
    exit 1
fi

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TOP="$ROOT/build/rpmbuild"
SRC="$ROOT/build/cache/ogc-rpms"
PKG="$ROOT/packages/fedora-kwe-remix-ogc-kernel"
STAGE="$ROOT/build/ogc-stage"

mkdir -p "$TOP"/{BUILD,BUILDROOT,RPMS,SOURCES,SPECS,SRPMS}

# Locate the kernel RPM structurally rather than hard-coding a version. The
# four files are kernel, kernel-core, kernel-modules and kernel-devel; never
# select kernel-devel-matched or kernel-headers.
shopt -s nullglob
core_rpm=("$SRC"/kernel-core-[0-9]*.rpm)
meta_rpm=("$SRC"/kernel-[0-9]*.rpm)
modules_rpm=("$SRC"/kernel-modules-[0-9]*.rpm)
devel_rpm=("$SRC"/kernel-devel-[0-9]*.rpm)
shopt -u nullglob
if [ "${#core_rpm[@]}" -ne 1 ] || [ "${#meta_rpm[@]}" -ne 1 ] || \
   [ "${#modules_rpm[@]}" -ne 1 ] || [ "${#devel_rpm[@]}" -ne 1 ]; then
    echo "ERROR: expected one each of the four OGC RPMs in $SRC." >&2
    echo "Run scripts/fetch-ogc-rpms.py first (fetch-inputs.sh does this)." >&2
    exit 1
fi

rpmver="$(rpm -qp --qf '%{VERSION}' "${core_rpm[0]}")"
rpmrel="$(rpm -qp --qf '%{RELEASE}' "${core_rpm[0]}")"

rm -rf "$STAGE" "$TOP/SPECS/kernel-ogc.spec"
mkdir -p "$STAGE"
for rpm in "${meta_rpm[0]}" "${core_rpm[0]}" "${modules_rpm[0]}" "${devel_rpm[0]}"; do
    echo "Extracting $(basename "$rpm")"
    ( cd "$STAGE" && rpm2cpio "$rpm" | cpio -idmu --quiet )
done

# The RPMs come from Universal Blue's signed akmods OGC build. Verify the
# kernel image before repackaging it; never sign locally with a KWEEMIX key.
CERT="$ROOT/packaging/ublue-kernel-signing.der"
PEM="$STAGE/.ublue-kernel-signing.pem"
KVER="$rpmver-$rpmrel.x86_64"
openssl x509 -inform DER -in "$CERT" -out "$PEM"
sbverify --cert "$PEM" "$STAGE/lib/modules/$KVER/vmlinuz"
rm -f "$PEM"

cp "$PKG/kernel-ogc.spec" "$TOP/SPECS/kernel-ogc.spec"
cp "$PKG/SOURCE-OFFER.txt" "$TOP/SOURCES/SOURCE-OFFER.txt"
rm -f "$TOP"/RPMS/x86_64/kernel-ogc-*.rpm

echo "Building kernel-ogc $rpmver-$rpmrel.kwe${KWE_OGC_RELEASE:-1} from Universal Blue-signed OGC binaries..."
rpmbuild -bb \
    --define "_topdir $TOP" \
    --define "ogc_version $rpmver" \
    --define "ogc_release $rpmrel" \
    --define "kwe_release ${KWE_OGC_RELEASE:-1}" \
    --define "ogc_stage $STAGE" \
    "$TOP/SPECS/kernel-ogc.spec"

echo
echo "Built kernel-ogc RPMs:"
find "$TOP/RPMS/x86_64" -maxdepth 1 -type f -name 'kernel-ogc-*.rpm' -printf '  %f\n' | sort
