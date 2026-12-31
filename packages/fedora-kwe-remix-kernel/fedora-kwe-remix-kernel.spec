Name:           fedora-kwe-remix-kernel
Version:        45
Release:        11%{?dist}
Summary:        Boot defaults, version locks, and maintenance helper for Fedora KWEEMIX
License:        MIT
URL:            https://github.com/fedora-kwe-remix/fedora-kwe-remix
Source0:        remixctl
Source1:        ensure-ogc-default
Source2:        fedora-kwe-remix-kernel-default.service
Source3:        remix-update.pub
Source4:        kwe
Source5:        ublue-kernel-signing.der
BuildArch:      noarch

Requires:       dnf5
Requires:       dnf5-plugins
Requires:       grubby
Requires:       kernel-ogc
Requires:       minisign
Requires:       mokutil
Requires:       python3

%description
Installs remixctl, the kwe short wrapper, version lock handling, and the
boot-default guard for Fedora KWEEMIX.

The OGC kernel is packaged as the install-only kernel-ogc family by
fedora-kwe-remix-ogc-kernel. It is separate from Fedora's stock kernel
packages, so both kernels can be updated independently.

Remix-managed packages (Fedora KWEEMIX packages, KineticWE, and kernel-ogc*)
are version-locked. remixctl update runs an ordinary DNF upgrade plus a
Flatpak update, then applies a published remix update if one exists. Stock
Fedora kernel packages update normally through DNF. A boot-time helper keeps
the newest installed OGC kernel as the default GRUB entry.

%prep
# no source archive to unpack

%build
# nothing to build

%install
install -Dpm0755 %{SOURCE0} %{buildroot}%{_bindir}/remixctl
install -Dpm0755 %{SOURCE4} %{buildroot}%{_bindir}/kwe
install -Dpm0755 %{SOURCE1} %{buildroot}%{_libexecdir}/fedora-kwe-remix/ensure-ogc-default
install -Dpm0644 %{SOURCE2} %{buildroot}%{_unitdir}/fedora-kwe-remix-kernel-default.service
install -Dpm0644 %{SOURCE3} %{buildroot}%{_datadir}/fedora-kwe-remix/remix-update.pub
install -Dpm0644 %{SOURCE5} %{buildroot}%{_datadir}/fedora-kwe-remix/uefi-kernel-signing.der

# Vendor-enabled unit (no systemctl call needed inside the installer chroot).
install -d %{buildroot}%{_unitdir}/multi-user.target.wants
ln -s ../fedora-kwe-remix-kernel-default.service \
    %{buildroot}%{_unitdir}/multi-user.target.wants/fedora-kwe-remix-kernel-default.service

%files
%{_bindir}/remixctl
%{_bindir}/kwe
%{_libexecdir}/fedora-kwe-remix/ensure-ogc-default
%{_unitdir}/fedora-kwe-remix-kernel-default.service
%{_unitdir}/multi-user.target.wants/fedora-kwe-remix-kernel-default.service
%{_datadir}/fedora-kwe-remix/remix-update.pub
%{_datadir}/fedora-kwe-remix/uefi-kernel-signing.der

%changelog
* Thu Dec 31 2026 Fedora KWEEMIX <noreply@example.invalid> - 45-11
- Ship the Universal Blue kernel-signing certificate and require mokutil
- Add 'remixctl secureboot status/enroll' and Secure Boot-aware boot defaults
- Update to remixctl 45-11

* Wed Dec 30 2026 Fedora KWEEMIX <noreply@example.invalid> - 45-10
- Rebrand helper output to Fedora KWEEMIX and bump remixctl to 45-10

* Wed Dec 30 2026 Fedora KWEEMIX <noreply@example.invalid> - 45-6
- Add the kwe short wrapper for remixctl

* Tue Dec 29 2026 Fedora KWEEMIX <noreply@example.invalid> - 45-5
- Ship remix update public key and minisign verification dependency
- remixctl update verifies and applies signed remix update manifests

* Tue Dec 29 2026 Fedora KWEEMIX <noreply@example.invalid> - 45-4
- Version-lock weecrag-system-loadout alongside KWE Welcome and remix packages

* Tue Dec 29 2026 Fedora KWEEMIX <noreply@example.invalid> - 45-3
- Version-lock remix-managed packages (remix packages, KineticWE, kernel-ogc*) while leaving stock kernel unlocked
- Add 'remixctl lock' and lock enforcement before 'remixctl update'
- Report locked remix packages and unconfigured remix update source in status/update
- Require dnf5-plugins for versionlock enforcement

* Tue Dec 29 2026 Fedora KWEEMIX <noreply@example.invalid> - 45-2
- Stop downloading OGC from an OCI artifact; use the separate kernel-ogc package family
- remixctl update is now DNF + Flatpak only and never touches kernel packages itself
- Remove the first-boot OGC installer service

* Tue Dec 29 2026 Fedora KWEEMIX <noreply@example.invalid> - 45-1
- Add remixctl, OGC OCI fetch/verify/install, and boot-default helpers
