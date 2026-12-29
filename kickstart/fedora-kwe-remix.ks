#version=F45
# Fedora KWE Remix - interactive Fedora 45 Everything kickstart.
#
# This file intentionally does NOT contain storage, bootloader, network,
# language/keyboard, timezone, root password, or user commands. Anaconda must
# remain interactive so the disk can be partitioned manually through the
# normal Everything "Installation Destination" spoke.
#
# The only preseeded answers are the packages that make this the remix:
# Fedora minimal core + KineticWE desktop + KWE Welcome + remix glue + git.
# LGL System Loadout is not preinstalled; KWE Welcome installs it on demand.
# Steam, Helium, Discord, ProtonPlus, etc. are installed later by the user.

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
%end

%post --log=/var/log/fedora-kwe-remix-ks-post.log
# Shorten BLS titles, install the themed /etc/default/grub settings (Anaconda's
# bootloader stage may have rewritten the file after package %post), regenerate
# GRUB, then make OGC the default entry.
if [ -x /usr/libexec/fedora-kwe-remix/retitle-bls ]; then
    /usr/libexec/fedora-kwe-remix/retitle-bls || :
fi
if [ -x /usr/libexec/fedora-kwe-remix/configure-grub-theme ]; then
    KWE_SKIP_GRUB_MKCONFIG=1 /usr/libexec/fedora-kwe-remix/configure-grub-theme install || :
fi
if command -v grub2-mkconfig >/dev/null 2>&1; then
    grub2-mkconfig -o /boot/grub2/grub.cfg >/dev/null 2>&1 || :
fi
ogc_kver="$(ls -1 /boot/vmlinuz-*-ogc* 2>/dev/null | sed 's#^.*/vmlinuz-##' | grep -E -- '-ogc[0-9]' | sort -V | tail -n 1)"
if [ -n "$ogc_kver" ] && [ -e "/boot/vmlinuz-$ogc_kver" ] && command -v grubby >/dev/null 2>&1; then
    grubby --set-default="/boot/vmlinuz-$ogc_kver" || :
fi
# Version-lock remix-managed packages (remix packages, KineticWE, kernel-ogc*)
# so ordinary DNF upgrades cannot move them; stock Fedora kernel stays unlocked.
if [ -x /usr/bin/remixctl ]; then
    /usr/bin/remixctl lock || :
fi
# Ensure the per-user first-login autostart entry exists for users Anaconda
# already created (KineticWE/Noctalia reads ~/.config/autostart, not /etc/xdg).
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
