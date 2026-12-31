#version=F45
# TEST-ONLY automated kickstart for Fedora KWEEMIX VM verification.
# This file is NOT shipped in the remix ISO. It exists only so the build can be
# installed unattended into a disposable QEMU disk. It uses a throwaway password.

lang en_US.UTF-8
keyboard us
timezone UTC --utc
network --bootproto=dhcp --device=link --activate --hostname=kwe-remix-test
services --enabled=sshd

rootpw --lock
user --name=crag --groups=wheel --plaintext --password=kwe-test-only

ignoredisk --only-use=vda
clearpart --all --initlabel --drives=vda
autopart --type=btrfs
bootloader --append=""

repo --name=fedora-kwe-remix --baseurl=file:///run/install/repo/kwe-remix-repo/

%packages
@core
kernel
kernel-ogc
fedora-kwe-remix-release
fedora-kwe-remix-desktop
fedora-kwe-remix-kernel
fedora-kwe-remix-grub-theme
weecrag-kwe-welcome
git
fastfetch
minisign
mokutil
%end

%post --log=/var/log/fedora-kwe-remix-ks-post.log
if [ -x /usr/libexec/fedora-kwe-remix/retitle-bls ]; then
    /usr/libexec/fedora-kwe-remix/retitle-bls || :
fi
if [ -x /usr/libexec/fedora-kwe-remix/configure-grub-theme ]; then
    KWE_SKIP_GRUB_MKCONFIG=1 /usr/libexec/fedora-kwe-remix/configure-grub-theme install || :
fi
if command -v grub2-mkconfig >/dev/null 2>&1; then
    grub2-mkconfig -o /boot/grub2/grub.cfg >/dev/null 2>&1 || :
fi
kwe_uefi_cert=/usr/share/fedora-kwe-remix/uefi-kernel-signing.der
if command -v mokutil >/dev/null 2>&1 &&
   mokutil --sb-state 2>/dev/null | grep -q 'SecureBoot enabled'; then
    if [ ! -f "$kwe_uefi_cert" ] || ! mokutil --test-key "$kwe_uefi_cert" >/dev/null 2>&1; then
        if [ -x /usr/bin/remixctl ]; then
            /usr/bin/remixctl secureboot enroll --password kweemix \
                >/var/log/fedora-kwe-remix-mok-enroll.log 2>&1 || :
        fi
    fi
fi
if [ -x /usr/libexec/fedora-kwe-remix/ensure-ogc-default ]; then
    /usr/libexec/fedora-kwe-remix/ensure-ogc-default || :
fi
if [ -x /usr/bin/remixctl ]; then
    /usr/bin/remixctl lock || :
fi
welcome_autostart=/etc/skel/.config/autostart/com.weecrag.kwe-welcome.desktop
if [ -f "$welcome_autostart" ]; then
    for home_dir in /home/*; do
        [ -d "$home_dir" ] || continue
        [ "$home_dir" = "/home/lost+found" ] && continue
        install -d -m0755 "$home_dir/.config" "$home_dir/.config/autostart" || continue
        install -m0644 "$welcome_autostart" "$home_dir/.config/autostart/com.weecrag.kwe-welcome.desktop" || continue
        owner="$(stat -c '%u:%g' "$home_dir" || true)"
        [ -n "$owner" ] && chown "$owner" "$home_dir/.config" "$home_dir/.config/autostart" "$home_dir/.config/autostart/com.weecrag.kwe-welcome.desktop" || :
    done
fi
# Seed fastfetch config and terminal launch hooks for users created before
# the desktop skel files were installed.
seed_user_file() {
    src="$1"; rel="$2"
    [ -f "$src" ] || return 0
    for home_dir in /home/*; do
        [ -d "$home_dir" ] || continue
        [ "$home_dir" = "/home/lost+found" ] && continue
        dest="$home_dir/$rel"
        [ -e "$dest" ] && continue
        install -d -m0755 "$(dirname "$dest")" || continue
        install -m0644 "$src" "$dest" || continue
        owner="$(stat -c '%u:%g' "$home_dir" || true)"
        [ -n "$owner" ] && chown -R "$owner" "$home_dir/.config" "$home_dir/.bashrc.d" 2>/dev/null || :
    done
}
seed_user_file /etc/skel/.config/fastfetch/config.jsonc .config/fastfetch/config.jsonc
seed_user_file /etc/skel/.bashrc.d/90-fastfetch.sh .bashrc.d/90-fastfetch.sh
seed_user_file /etc/skel/.config/fish/functions/fish_greeting.fish .config/fish/functions/fish_greeting.fish
%end

reboot --eject
