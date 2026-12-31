#!/bin/bash
# Rebuild the Fedora KWEEMIX RPMs. Must run inside the devbox distrobox.
set -euo pipefail

if [ ! -e /run/.containerenv ] || [ ! -e /etc/fedora-kwe-remix-devbox ]; then
    echo "ERROR: build-rpms.sh must run inside the devbox distrobox." >&2
    echo "Run: make rpms   (or: distrobox enter devbox -- ...)" >&2
    exit 1
fi

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TOP="$ROOT/build/rpmbuild"

rm -rf "$TOP"
mkdir -p "$TOP"/{BUILD,BUILDROOT,RPMS,SOURCES,SPECS,SRPMS}

copy_release() {
    local pkg="$ROOT/packages/fedora-kwe-remix-release"
    cp "$pkg/fedora-kwe-remix-release" \
       "$pkg/fedora-kwe-remix-copr.repo" \
       "$pkg/fedora-kwe-remix-local.repo" \
       "$pkg/RPM-GPG-KEY-theblackdon-kwee" \
       "$pkg/RPM-GPG-KEY-linuxgamerlife-lgl-toolkit" \
       "$pkg/RPM-GPG-KEY-punktfunk" \
       "$pkg/RPM-GPG-KEY-punktfunk-repository" \
       "$ROOT/LICENSE" \
       "$TOP/SOURCES/"
    cp "$pkg/fedora-kwe-remix-release.spec" "$TOP/SPECS/"
}

copy_wallpapers() {
    local pkg="$ROOT/packages/fedora-kwe-remix-wallpapers"
    cp "$pkg/wallpaper-default.png" "$pkg/90-fedora-kwe-remix.toml" "$TOP/SOURCES/"
    cp "$pkg/fedora-kwe-remix-wallpapers.spec" "$TOP/SPECS/"
}

copy_desktop() {
    local pkg="$ROOT/packages/fedora-kwe-remix-desktop"
    cp "$pkg/greeter-setup" \
       "$pkg/fastfetch-config.jsonc" \
       "$pkg/90-fastfetch.sh" \
       "$pkg/fish_greeting.fish" \
       "$TOP/SOURCES/"
    cp "$pkg/fedora-kwe-remix-desktop.spec" "$TOP/SPECS/"
}

copy_kernel() {
    local pkg="$ROOT/packages/fedora-kwe-remix-kernel"
    cp "$ROOT/src/remixctl/remixctl" \
       "$pkg/ensure-ogc-default" \
       "$pkg/fedora-kwe-remix-kernel-default.service" \
       "$pkg/kwe" \
       "$ROOT/packaging/remix-update.pub" \
       "$ROOT/packaging/ublue-kernel-signing.der" \
       "$TOP/SOURCES/"
    cp "$pkg/fedora-kwe-remix-kernel.spec" "$TOP/SPECS/"
}

copy_grub_theme() {
    local pkg="$ROOT/packages/fedora-kwe-remix-grub-theme"
    tar --sort=name --mtime='UTC 2026-01-01' --owner=0 --group=0 --numeric-owner \
        --transform='s|^|fedora-kwe-remix-grub-theme-45/|' \
        -czf "$TOP/SOURCES/fedora-kwe-remix-grub-theme-45.tar.gz" \
        -C "$pkg" theme licenses NOTICE
    cp "$pkg/retitle-bls" \
       "$pkg/99-fedora-kwe-remix-title.install" \
       "$pkg/configure-grub-theme" \
       "$TOP/SOURCES/"
    cp "$pkg/fedora-kwe-remix-grub-theme.spec" "$TOP/SPECS/"
}

copy_welcome() {
    local app="$ROOT/apps/weecrag-kwe-welcome"
    local version
    version="$(sed -n 's/^Version:[[:space:]]*//p' "$app/packaging/weecrag-kwe-welcome.spec" | head -n 1)"
    tar --sort=name --mtime='UTC 2026-01-01' --owner=0 --group=0 --numeric-owner \
        --exclude='./build' --exclude='./result' --exclude='./.git' \
        --exclude='./.copr' --exclude='*.rpm' --exclude='*.src.rpm' \
        --transform="s|^\.|weecrag-kwe-welcome-${version}|" \
        -czf "$TOP/SOURCES/weecrag-kwe-welcome-${version}.tar.gz" \
        -C "$app" .
    cp "$app/packaging/weecrag-kwe-welcome.spec" "$TOP/SPECS/"
}

copy_loadout() {
    local app="$ROOT/apps/weecrag-system-loadout"
    local version
    version="$(sed -n 's/^Version:[[:space:]]*//p' "$app/packaging/weecrag-system-loadout.spec" | head -n 1)"
    tar --sort=name --mtime='UTC 2026-01-01' --owner=0 --group=0 --numeric-owner \
        --exclude='./build' --exclude='./result' --exclude='./.git' \
        --exclude='./.copr' --exclude='*.rpm' --exclude='*.src.rpm' \
        --transform="s|^\.|weecrag-system-loadout-${version}|" \
        -czf "$TOP/SOURCES/weecrag-system-loadout-${version}.tar.gz" \
        -C "$app" .
    cp "$app/packaging/weecrag-system-loadout.spec" "$TOP/SPECS/"
}

copy_release
copy_wallpapers
copy_desktop
copy_kernel
copy_grub_theme
copy_welcome
copy_loadout

# Build every package except the release package first: the release package
# embeds the built KWE System Loadout RPM in the persistent local repository.
for spec in "$TOP"/SPECS/*.spec; do
    [ "$(basename "$spec")" = "fedora-kwe-remix-release.spec" ] && continue
    echo "==> Building $(basename "$spec")"
    rpmbuild -bb --define "_topdir $TOP" "$spec"
done

rm -rf "$TOP/LOCALREPO"
mkdir -p "$TOP/LOCALREPO/repo"
cp "$TOP"/RPMS/x86_64/weecrag-system-loadout-[0-9]*.rpm "$TOP/LOCALREPO/repo/"
createrepo_c --checksum sha256 "$TOP/LOCALREPO/repo" >/dev/null
tar --sort=name --mtime='UTC 2026-01-01' --owner=0 --group=0 --numeric-owner \
    -czf "$TOP/SOURCES/fedora-kwe-remix-local-repo.tar.gz" -C "$TOP/LOCALREPO" repo

for spec in "$TOP"/SPECS/fedora-kwe-remix-release.spec; do
    echo "==> Building $(basename "$spec")"
    rpmbuild -bb --define "_topdir $TOP" "$spec"
done

echo
echo "Built RPMs:"
find "$TOP/RPMS" -type f -name '*.rpm' -printf '  %f\n' | sort
