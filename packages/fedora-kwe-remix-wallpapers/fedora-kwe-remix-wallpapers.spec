Name:           fedora-kwe-remix-wallpapers
Version:        45
Release:        10%{?dist}
Summary:        Default KineticWE wallpaper and Noctalia defaults for Fedora KWEEMIX
License:        LicenseRef-User-Supplied-Wallpaper
URL:            https://github.com/fedora-kwe-remix/fedora-kwe-remix
Source0:        wallpaper-default.png
Source1:        90-fedora-kwe-remix.toml
BuildArch:      noarch

%description
Installs the Fedora KWEEMIX default wallpaper and the Noctalia user defaults
applied to newly created accounts.

The wallpaper image was supplied by the remix author. Its redistribution
rights must be confirmed before this package is published publicly.

%prep
# no source archive to unpack

%build
# nothing to build

%install
install -Dpm0644 %{SOURCE0} %{buildroot}%{_datadir}/wallpapers/fedora-kwe-remix/default.png
install -Dpm0644 %{SOURCE1} %{buildroot}%{_sysconfdir}/skel/.config/noctalia-kwe/90-fedora-kwe-remix.toml

%files
%{_datadir}/wallpapers/fedora-kwe-remix/default.png
%{_sysconfdir}/skel/.config/noctalia-kwe/90-fedora-kwe-remix.toml

%changelog
* Wed Dec 30 2026 Fedora KWEEMIX <noreply@example.invalid> - 45-10
- Rebrand to Fedora KWEEMIX and align with the 45-10 remix package set

* Wed Dec 30 2026 Fedora KWEEMIX <noreply@example.invalid> - 45-6
- Align package release with the 45-6 remix package set

* Tue Dec 29 2026 Fedora KWEEMIX <noreply@example.invalid> - 45-1
- Add the user-supplied default wallpaper and Noctalia skel defaults
