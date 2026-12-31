#!/bin/bash
# One-time setup inside the devbox distrobox. Never run this on the host.
# It installs ISO build tools and enables the COPR repositories used to fetch
# the pinned KineticWE and LGL System Loadout RPMs that go into the local ISO
# repository. All changes are confined to the devbox container.
set -euo pipefail

if [ ! -e /run/.containerenv ]; then
    echo "ERROR: this script must be run inside the devbox distrobox, not on the host." >&2
    exit 1
fi
if [ "$(id -u)" -ne 0 ]; then
    echo "ERROR: run this setup script as root inside devbox (sudo)." >&2
    exit 1
fi

dnf -y install \
    lorax xorriso isomd5sum createrepo_c rpm-build rpmdevtools \
    dnf-plugins-core dnf5-plugins pykickstart skopeo jq wget tar gzip \
    bzip2 xz rsync genisoimage squashfs-tools gawk grub2-tools-extra \
    mtools dosfstools minisign sbsigntools mokutil openssl \
    cmake cmake-rpm-macros ninja-build gcc-c++ gtk4-devel gtkmm4.0-devel \
    libadwaita-devel glib2-devel glibmm2.68-devel json-glib-devel \
    pkgconf-pkg-config desktop-file-utils appstream xorg-x11-server-Xvfb \
    python3

for project in theblackdon/kwee linuxgamerlife/lgl-toolkit imput/helium; do
    if ! dnf repolist --enabled 2>/dev/null | grep -q "${project##*/}"; then
        dnf -y copr enable "$project"
    fi
done

touch /etc/fedora-kwe-remix-devbox
echo "devbox setup complete; build marker: /etc/fedora-kwe-remix-devbox"
