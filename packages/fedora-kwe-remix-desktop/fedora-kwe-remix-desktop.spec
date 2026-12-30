Name:           fedora-kwe-remix-desktop
Version:        45
Release:        10%{?dist}
Summary:        KineticWE desktop defaults for Fedora KWEEMIX
License:        MIT
URL:            https://github.com/fedora-kwe-remix/fedora-kwe-remix
Source0:        greeter-setup
Source1:        fastfetch-config.jsonc
Source2:        90-fastfetch.sh
Source3:        fish_greeting.fish
BuildArch:      noarch

Requires:       dbus-daemon
Requires:       fedora-kwe-remix-wallpapers
Requires:       kineticwe
Requires:       kineticwe-greeter
Requires:       polkit
Requires:       policycoreutils
Requires:       shadow-utils

%description
Configures the minimal KineticWE desktop installed by Fedora KWEEMIX.

The package owns the one-time, non-interactive setup that the upstream
kineticwe-greeter package normally asks the user to run manually:

  * creates the unprivileged greeter account;
  * points greetd at /usr/bin/noctalia-greeter-session;
  * patches the PAM session for systemd/elogind integration;
  * enables greetd and graphical.target;
  * writes the declarative greeter.toml with KineticWE as the default
    session and the remix wallpaper on the login screen.

No application packages (Steam, Helium, Discord, ProtonPlus, etc.) are
installed here. LGL System Loadout is not preinstalled; KWE Welcome offers to
install it on demand and remains the full app installer.

%prep
# no source archive to unpack

%build
# nothing to build

%install
install -Dpm0755 %{SOURCE0} %{buildroot}%{_libexecdir}/fedora-kwe-remix/greeter-setup
install -Dpm0644 %{SOURCE1} %{buildroot}%{_sysconfdir}/skel/.config/fastfetch/config.jsonc
install -Dpm0644 %{SOURCE2} %{buildroot}%{_sysconfdir}/skel/.bashrc.d/90-fastfetch.sh
install -Dpm0644 %{SOURCE3} %{buildroot}%{_sysconfdir}/skel/.config/fish/functions/fish_greeting.fish

%post
if [ "$1" -eq 1 ]; then
    /usr/libexec/fedora-kwe-remix/greeter-setup || :
fi

%files
%{_libexecdir}/fedora-kwe-remix/greeter-setup
%{_sysconfdir}/skel/.config/fastfetch/config.jsonc
%{_sysconfdir}/skel/.bashrc.d/90-fastfetch.sh
%{_sysconfdir}/skel/.config/fish/functions/fish_greeting.fish

%changelog
* Wed Dec 30 2026 Fedora KWEEMIX <noreply@example.invalid> - 45-10
- Rebrand to Fedora KWEEMIX and align with the 45-10 remix package set

* Wed Dec 30 2026 Fedora KWEEMIX <noreply@example.invalid> - 45-6
- Align package release with the 45-6 remix package set

* Tue Dec 29 2026 Fedora KWEEMIX <noreply@example.invalid> - 45-3
- Ship default fastfetch config and bash/fish startup hooks in /etc/skel

* Tue Dec 29 2026 Fedora KWEEMIX <noreply@example.invalid> - 45-2
- Stop requiring lgl-system-loadout; KWE Welcome installs it on demand

* Tue Dec 29 2026 Fedora KWEEMIX <noreply@example.invalid> - 45-1
- Configure KineticWE's greeter and minimal desktop defaults non-interactively
