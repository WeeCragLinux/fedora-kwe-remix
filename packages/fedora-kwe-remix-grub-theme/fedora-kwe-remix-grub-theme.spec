Name:           fedora-kwe-remix-grub-theme
Version:        45
Release:        3%{?dist}
Summary:        Elegant-adapted GRUB theme for Fedora KWE Remix
License:        GPL-3.0-only
URL:            https://github.com/vinceliuice/Elegant-grub2-themes
Source0:        fedora-kwe-remix-grub-theme-45.tar.gz
Source1:        retitle-bls
Source2:        99-fedora-kwe-remix-title.install
Source3:        configure-grub-theme
BuildArch:      noarch

Requires:       gawk
Requires:       grub2-tools

%description
A custom GRUB theme adapted from Elegant GRUB2 Themes (vinceliuice), Float /
right / dark variant, using the Fedora KWE Remix bridge wallpaper and a KWE
wordmark.

Includes a helper and kernel-install plugin that give BLS entries short
Fedora KWE Remix titles while preserving the stock and OGC kernel choices.

%prep
%setup -q

%build
# static assets are shipped in the source archive

%install
install -d %{buildroot}/boot/grub2/themes/fedora-kwe-remix
cp -a theme/. %{buildroot}/boot/grub2/themes/fedora-kwe-remix/
install -Dpm0755 %{SOURCE1} %{buildroot}%{_libexecdir}/fedora-kwe-remix/retitle-bls
install -Dpm0755 %{SOURCE2} %{buildroot}%{_sysconfdir}/kernel/install.d/99-fedora-kwe-remix-title.install
install -Dpm0755 %{SOURCE3} %{buildroot}%{_libexecdir}/fedora-kwe-remix/configure-grub-theme
install -d %{buildroot}%{_licensedir}/%{name}
cp -a licenses/. %{buildroot}%{_licensedir}/%{name}/
install -m 0644 NOTICE %{buildroot}%{_licensedir}/%{name}/NOTICE

%post
# Configure /etc/default/grub in the install chroot without regenerating the
# GRUB config; Anaconda / the kickstart %post does that after BLS retitling.
KWE_SKIP_GRUB_MKCONFIG=1 /usr/libexec/fedora-kwe-remix/configure-grub-theme install || :
# On a normally running system (package update), regenerate immediately.
if [ -d /run/systemd/system ] && [ -f /boot/grub2/grub.cfg ]; then
    /usr/libexec/fedora-kwe-remix/configure-grub-theme install || :
fi

%preun
if [ "$1" -eq 0 ]; then
    /usr/libexec/fedora-kwe-remix/configure-grub-theme uninstall || :
fi

%files
/boot/grub2/themes/fedora-kwe-remix
%{_sysconfdir}/kernel/install.d/99-fedora-kwe-remix-title.install
%{_libexecdir}/fedora-kwe-remix/retitle-bls
%{_libexecdir}/fedora-kwe-remix/configure-grub-theme
%{_licensedir}/%{name}

%changelog
* Tue Dec 29 2026 Fedora KWE Remix <noreply@example.invalid> - 45-3
- Use lossless dithered background.png and 32-bit GRUB graphics modes

* Tue Dec 29 2026 Fedora KWE Remix <noreply@example.invalid> - 45-2
- Remove the KWE badge from the wallpaper card image
- Reduce boot entry fonts and selection pill geometry so full titles fit at
  1920x1080 and 2560x1440

* Tue Dec 29 2026 Fedora KWE Remix <noreply@example.invalid> - 45-1
- Adapt Elegant GRUB2 Themes Float/right/dark to the KWE Remix wallpaper and layout
- Add BLS title retitling and kernel-install plugin
- Add Fedora GRUB theme configuration helper
