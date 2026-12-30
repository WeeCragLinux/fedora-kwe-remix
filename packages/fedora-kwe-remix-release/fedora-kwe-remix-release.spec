Name:           fedora-kwe-remix-release
Version:        45
Release:        10%{?dist}
Summary:        Fedora KWEEMIX release identity and repositories
License:        MIT
URL:            https://github.com/fedora-kwe-remix/fedora-kwe-remix
Source0:        fedora-kwe-remix-release
Source1:        fedora-kwe-remix-copr.repo
Source2:        RPM-GPG-KEY-theblackdon-kwee
Source3:        RPM-GPG-KEY-linuxgamerlife-lgl-toolkit
Source4:        LICENSE
Source5:        fedora-kwe-remix-local-repo.tar.gz
Source6:        fedora-kwe-remix-local.repo
Source7:        RPM-GPG-KEY-punktfunk
Source8:        RPM-GPG-KEY-punktfunk-repository
BuildArch:      noarch

Requires:       fedora-release

%description
Release identity and update repositories for Fedora KWEEMIX.

This package does not replace fedora-release or /etc/os-release yet. It adds
the remix marker file, the KineticWE and LGL Toolkit COPR repositories, and a
persistent local repository containing KWE System Loadout for on-demand
installation from KWE Welcome.

%prep
# no source archive to unpack

%build
# nothing to build

%install
install -Dpm0644 %{SOURCE0} %{buildroot}%{_sysconfdir}/fedora-kwe-remix-release
install -Dpm0644 %{SOURCE1} %{buildroot}%{_sysconfdir}/yum.repos.d/fedora-kwe-remix-copr.repo
install -Dpm0644 %{SOURCE2} %{buildroot}%{_sysconfdir}/pki/rpm-gpg/RPM-GPG-KEY-theblackdon-kwee
install -Dpm0644 %{SOURCE3} %{buildroot}%{_sysconfdir}/pki/rpm-gpg/RPM-GPG-KEY-linuxgamerlife-lgl-toolkit
install -Dpm0644 %{SOURCE7} %{buildroot}%{_sysconfdir}/pki/rpm-gpg/RPM-GPG-KEY-punktfunk
install -Dpm0644 %{SOURCE8} %{buildroot}%{_sysconfdir}/pki/rpm-gpg/RPM-GPG-KEY-punktfunk-repository
install -Dpm0644 %{SOURCE4} %{buildroot}%{_licensedir}/%{name}/LICENSE
mkdir -p %{buildroot}%{_datadir}/fedora-kwe-remix
tar -xzf %{SOURCE5} -C %{buildroot}%{_datadir}/fedora-kwe-remix
install -Dpm0644 %{SOURCE6} %{buildroot}%{_sysconfdir}/yum.repos.d/fedora-kwe-remix-local.repo

%post
# Import the two COPR signing keys into the RPM database so the first DNF
# upgrade can verify KineticWE and LGL packages without an extra prompt.
rpm --import /etc/pki/rpm-gpg/RPM-GPG-KEY-theblackdon-kwee || :
rpm --import /etc/pki/rpm-gpg/RPM-GPG-KEY-linuxgamerlife-lgl-toolkit || :
rpm --import /etc/pki/rpm-gpg/RPM-GPG-KEY-punktfunk || :
rpm --import /etc/pki/rpm-gpg/RPM-GPG-KEY-punktfunk-repository || :

%files
%{_sysconfdir}/fedora-kwe-remix-release
%{_sysconfdir}/yum.repos.d/fedora-kwe-remix-copr.repo
%{_sysconfdir}/pki/rpm-gpg/RPM-GPG-KEY-theblackdon-kwee
%{_sysconfdir}/pki/rpm-gpg/RPM-GPG-KEY-linuxgamerlife-lgl-toolkit
%{_sysconfdir}/pki/rpm-gpg/RPM-GPG-KEY-punktfunk
%{_sysconfdir}/pki/rpm-gpg/RPM-GPG-KEY-punktfunk-repository
%{_licensedir}/%{name}/LICENSE
%{_sysconfdir}/yum.repos.d/fedora-kwe-remix-local.repo
%{_datadir}/fedora-kwe-remix/repo

%changelog
* Wed Dec 30 2026 Fedora KWEEMIX <noreply@example.invalid> - 45-10
- Rebrand release identity to Fedora KWEEMIX, refresh the embedded
  repository with KWE System Loadout 1.0.7, and align with the 45-10 set

* Wed Dec 30 2026 Fedora KWEEMIX <noreply@example.invalid> - 45-6
- Align package release with the 45-6 remix package set

* Tue Dec 29 2026 Fedora KWEEMIX <noreply@example.invalid> - 45-5
- Refresh embedded local repository with KWE System Loadout 1.0.6
  (Punktfunk now installs from its official Flatpak remote)

* Tue Dec 29 2026 Fedora KWEEMIX <noreply@example.invalid> - 45-4
- Ship and import Punktfunk package and repository GPG keys
- Refresh the embedded local repository with KWE System Loadout 1.0.6

* Tue Dec 29 2026 Fedora KWEEMIX <noreply@example.invalid> - 45-3
- Add a persistent local remix DNF repository containing KWE System Loadout

* Tue Dec 29 2026 Fedora KWEEMIX <noreply@example.invalid> - 45-2
- Clarify COPR repo comments for version-locked KineticWE and on-demand LGL install

* Tue Dec 29 2026 Fedora KWEEMIX <noreply@example.invalid> - 45-1
- Initial remix release package
