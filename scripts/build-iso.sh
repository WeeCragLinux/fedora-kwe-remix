#!/bin/bash
# Build the Fedora KWE Remix netinstall ISO inside the devbox distrobox.
# The host filesystem is only used for the shared project directory; no host
# packages, repositories, boot files, or system configuration are modified.
set -euo pipefail

if [ ! -e /run/.containerenv ] || [ ! -e /etc/fedora-kwe-remix-devbox ]; then
    echo "ERROR: build-iso.sh must run inside the devbox distrobox." >&2
    echo "Run: distrobox enter devbox -- bash $0" >&2
    exit 1
fi

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
CACHE="$ROOT/build/cache"
ISO_NAME="Fedora-Everything-netinst-x86_64-45-1.4.iso"
BASE_ISO="$CACHE/iso/$ISO_NAME"
OUT_DIR="$ROOT/out/iso"
OUT_ISO="${KWE_REMIX_ISO_OUT:-$OUT_DIR/fedora-kwe-remix-45-x86_64.iso}"
VOLID="${KWE_REMIX_VOLID:-FEDORA-KWE-REMIX-45}"
KS_SOURCE="${KWE_REMIX_KS:-$ROOT/kickstart/fedora-kwe-remix.ks}"
REPO_DIR="$ROOT/build/iso/kwe-remix-repo"
KS_STAGE="$ROOT/build/iso/$(basename "$KS_SOURCE")"
mkdir -p "$(dirname "$OUT_ISO")"

if [ ! -f "$BASE_ISO" ] || ! ls "$CACHE"/copr-rpms/*.rpm >/dev/null 2>&1 \
   || [ ! -f "$CACHE/ogc-rpms/source.json" ]; then
    "$ROOT/scripts/fetch-inputs.sh"
fi

"$ROOT/scripts/build-rpms.sh"
"$ROOT/scripts/build-ogc-rpms.sh"

rm -rf "$REPO_DIR"
mkdir -p "$REPO_DIR" "$ROOT/build/iso" "$OUT_DIR"

# The local repository contains the six remix packages (including KWE Welcome),
# the four kernel-ogc packages (meta, core, modules, optional devel), and the
# COPR desktop packages (KineticWE x4 plus LGL System Loadout, which is embedded
# for reference but no longer preinstalled). Fedora dependencies, including the
# stock Fedora kernel, are resolved from the normal Everything/updates network
# repositories by Anaconda.
cp "$ROOT"/build/rpmbuild/RPMS/noarch/*.rpm "$REPO_DIR"/
cp "$ROOT"/build/rpmbuild/RPMS/x86_64/kernel-ogc-*.rpm "$REPO_DIR"/
cp "$ROOT"/build/rpmbuild/RPMS/x86_64/weecrag-kwe-welcome-[0-9]*.rpm "$REPO_DIR"/
cp "$ROOT"/build/rpmbuild/RPMS/x86_64/weecrag-system-loadout-[0-9]*.rpm "$REPO_DIR"/
cp "$CACHE"/copr-rpms/*.rpm "$REPO_DIR"/
rm -f "$REPO_DIR"/lgl-system-loadout-*.rpm
createrepo_c --checksum sha256 "$REPO_DIR" >/dev/null

echo "Local ISO repository:"
find "$REPO_DIR" -maxdepth 1 -type f -name '*.rpm' -printf '  %f\n' | sort

cp "$KS_SOURCE" "$KS_STAGE"
rm -f "$OUT_ISO" "$OUT_ISO.sha256"

WORK="$ROOT/build/iso/work"
rm -rf "$WORK"
mkdir -p "$WORK"

# mkksiso normally rebuilds the appended EFI System Partition with mkefiboot,
# which needs losetup/mount and therefore privileges devbox does not have.
# Instead:
#   1. mkksiso updates the ISO root, boot configs and volume label without
#      touching the EFI image (--skip-mkefiboot);
#   2. we rebuild the same-sized FAT16 EFI image with mtools from the updated
#      /EFI tree, including the updated grub.cfg/BOOT.conf;
#   3. xorriso replaces GPT partition 2 and replays the El Torito boot catalog;
#   4. implantisomd5 writes the final media checksum.
INTERMEDIATE="$WORK/fedora-kwe-remix-intermediate.iso"
mkksiso \
    --skip-mkefiboot \
    -V "$VOLID" \
    --ks "$KS_STAGE" \
    --add "$REPO_DIR" \
    "$BASE_ISO" "$INTERMEDIATE"

# The original Fedora Everything ISO stores the EFI System Partition as GPT
# partition 2. Read its start/size from the base ISO report.
EFI_GEOMETRY="$(xorriso -indev "$BASE_ISO" -report_system_area plain 2>/dev/null \
    | awk '$1=="GPT" && $2=="start" && $3=="and" && $4=="size" && $5==":" && $6==2 {print $7, $8; exit}')"
EFI_START="$(awk '{print $1}' <<<"$EFI_GEOMETRY")"
EFI_BLOCKS="$(awk '{print $2}' <<<"$EFI_GEOMETRY")"
[ -n "$EFI_START" ] && [ -n "$EFI_BLOCKS" ] || { echo "ERROR: could not determine EFI partition geometry" >&2; exit 1; }
EFI_BYTES=$((EFI_BLOCKS * 512))
echo "Rebuilding EFI System Partition: $EFI_BLOCKS blocks ($EFI_BYTES bytes)"

mkdir -p "$WORK/efi-image" "$WORK/efi-image/EFI"
# xorriso -extract of a directory writes that directory's contents into the
# destination path, so target efi-image/EFI explicitly.
xorriso -osirrox on -indev "$INTERMEDIATE" -extract /EFI "$WORK/efi-image/EFI" >/dev/null 2>&1
EFI_TREE="$WORK/efi-image"
[ -f "$EFI_TREE/EFI/BOOT/grub.cfg" ] || { echo "ERROR: EFI grub.cfg missing from intermediate ISO" >&2; exit 1; }
grep -q "inst.ks=hd:LABEL=$VOLID:/$(basename "$KS_SOURCE")" "$EFI_TREE/EFI/BOOT/grub.cfg" \
    || { echo "ERROR: updated EFI grub.cfg does not contain inst.ks" >&2; exit 1; }

EFI_IMG="$WORK/efiboot.img"
truncate -s "$EFI_BYTES" "$EFI_IMG"
mkfs.fat -F 16 -n ANACONDA "$EFI_IMG" >/dev/null
mcopy -s -i "$EFI_IMG" "$EFI_TREE/EFI" ::/
mdir -i "$EFI_IMG" ::/EFI/BOOT >/dev/null

xorriso \
    -indev "$INTERMEDIATE" -outdev "$OUT_ISO" \
    -boot_image any replay \
    -append_partition 2 C12A7328-F81F-11D2-BA4B-00A0C93EC93B "$EFI_IMG" \
    >/dev/null 2>&1
chmod 0644 "$OUT_ISO"
implantisomd5 "$OUT_ISO" >/dev/null

( cd "$(dirname "$OUT_ISO")" && sha256sum "$(basename "$OUT_ISO")" > "$(basename "$OUT_ISO").sha256" )

echo
echo "Built ISO:"
ls -lh "$OUT_ISO" "$OUT_ISO.sha256"
