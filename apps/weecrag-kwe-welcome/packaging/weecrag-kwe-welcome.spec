Name:           weecrag-kwe-welcome
Version:        2.6.7
Release:        1%{?dist}
Summary:        First-login welcome helper for Fedora KWEEMIX

License:        MIT
URL:            https://github.com/weecrag/fedora-kwe-remix
Source0:        %{name}-%{version}.tar.gz

BuildRequires:  cmake >= 3.20
BuildRequires:  gcc-c++
BuildRequires:  ninja-build
BuildRequires:  pkgconfig(gtk4)
BuildRequires:  pkgconfig(gtkmm-4.0) >= 4.20
BuildRequires:  pkgconfig(libadwaita-1) >= 1.6
BuildRequires:  pkgconfig(glib-2.0)
BuildRequires:  pkgconfig(gio-2.0)
BuildRequires:  pkgconfig(glibmm-2.68)
BuildRequires:  pkgconfig(giomm-2.68)
BuildRequires:  desktop-file-utils
BuildRequires:  appstream
BuildRequires:  xorg-x11-server-Xvfb

Requires:       hicolor-icon-theme
Requires:       polkit
Requires:       /usr/bin/dnf
Requires:       dnf5-plugins
Requires:       curl
Requires:       git
Recommends:     flatpak

%description
KWE Welcome is a first-login welcome helper for Fedora KWEEMIX. It provides
a Noctalia-style sidebar with DNF parallel download tweaks, enabling optional
repositories (RPM Fusion Free, RPM Fusion Nonfree, Terra), running kwe update
(the remixctl wrapper), reading an update guide, installing KWE System Loadout on demand,
choosing a first browser from the list synced from LGL System Loadout, and
cloning wallpaper collections with git. Changes happen only after the user
confirms and authenticates where required.

%prep
%autosetup -n %{name}-%{version}

%build
%cmake -DBUILD_TESTING=ON
%cmake_build

%install
%cmake_install

%check
%ctest --output-on-failure
desktop-file-validate %{buildroot}%{_datadir}/applications/com.weecrag.kwe-welcome.desktop
appstreamcli validate --no-net %{buildroot}%{_datadir}/metainfo/com.weecrag.kwe-welcome.metainfo.xml

%files
%license LICENSE LICENSES/LGL-System-Loadout-MIT.txt
%doc README.md CHANGELOG.md HELP.md THIRD_PARTY_NOTICES.md
%{_bindir}/weecrag-kwe-welcome
%{_libexecdir}/weecrag-kwe-welcome/weecrag-kwe-welcome-helper
%{_datadir}/applications/com.weecrag.kwe-welcome.desktop
%{_datadir}/metainfo/com.weecrag.kwe-welcome.metainfo.xml
%config(noreplace) %{_sysconfdir}/skel/.config/autostart/com.weecrag.kwe-welcome.desktop
%{_datadir}/icons/hicolor/48x48/apps/weecrag-kwe-welcome.png
%{_datadir}/icons/hicolor/64x64/apps/weecrag-kwe-welcome.png
%{_datadir}/icons/hicolor/128x128/apps/weecrag-kwe-welcome.png
%{_datadir}/icons/hicolor/256x256/apps/weecrag-kwe-welcome.png
%{_datadir}/icons/hicolor/scalable/actions/wc-*-symbolic.svg

%changelog
* Wed Dec 30 2026 WeeCrag - 2.6.7-1
- Rebrand user-facing name to Fedora KWEEMIX

* Wed Dec 30 2026 WeeCrag - 2.6.6-1
- Update the Update tab, Updating Guide, help docs, and activity log to
  document the kwe wrapper for remixctl (kwe update/status/lock)

* Tue Dec 29 2026 WeeCrag - 2.6.5-1
- Update About credits and wording, including the C++20/GTK 4/gtkmm/libadwaita stack

* Tue Dec 29 2026 WeeCrag - 2.6.4-1
- Fix vertical clipping of the slider value numbers and repaint artifacts

* Tue Dec 29 2026 WeeCrag - 2.6.3-1
- Remove Brave from the browser list and bundled assets
- Improve label wrapping so long text is not clipped

* Tue Dec 29 2026 WeeCrag - 2.6.2-1
- Update Updating Guide and help/README docs for signed GitHub Releases
  updates and KWE System Loadout; include weecrag-system-loadout in locks
- Point About website to the WeeCragLinux GitHub repository

* Tue Dec 29 2026 WeeCrag - 2.6.1-1
- Fix two-digit download slider value width
- Use KWE System Loadout icon and LOCAL REMIX REPO source chip on the
  System Loadout page

* Tue Dec 29 2026 WeeCrag - 2.6.0-1
- Install KWE System Loadout on demand from the local remix DNF repository
  and version-lock it after installation
- Update the System Loadout section to show Install/Open actions and status

* Tue Dec 29 2026 WeeCrag - 2.5.0-1
- Rename the LGL Loadout section to System Loadout and open the preinstalled
  KWE System Loadout app instead of installing upstream LGL on demand

* Tue Dec 29 2026 WeeCrag - 2.4.0-1
- Remove the app title bar/headerbar; window is borderless with primary action
  in the content top-right and menu/Skip in the sidebar footer
- Shrink sidebar search field, navigation rows, icons, section labels, and
  sidebar width to match Noctalia Settings proportions
- Explicitly apply the Noctalia palette background to the window, content
  pane, workspace, scroller and root containers so no system GTK background
  colour leaks through

* Tue Dec 29 2026 WeeCrag - 2.3.0-1
- Follow the active Noctalia GTK colour scheme at runtime (noctalia.css,
  gtk.css import fallback, and color-schemes/noctalia.colors fallback) with
  live file watching
- Restyle the entire app with the Kinetic Settings / Noctalia visual language:
  palette-driven indigo surfaces, lavender/accent selections, Kinetic-style
  cards, buttons, chips, sliders, headerbar and bottom sheet
- Bundle custom Tabler-style symbolic SVG icons in GResource and hicolor so
  the app no longer depends on the desktop GTK icon theme

* Tue Dec 29 2026 WeeCrag - 2.2.0-1
- Add Wallpapers section: clone/update TheBlackDon, LinuxGamerLife, and
  WeeCrag wallpaper repositories as the user with git into ~/Pictures/Wallpapers
- Add Repositories section: enable RPM Fusion Free, RPM Fusion Nonfree, and
  Terra through fixed allowlisted helper operations
- Replace the app artwork with the KineticWE logo
- Add git dependency and core catalogs/tests for wallpaper sources and
  repositories

* Tue Dec 29 2026 WeeCrag - 2.1.0-1
- Rebuilt the entire UI against the Noctalia Settings visual language:
  flat inset cards, solid accent sidebar selection, custom non-button
  navigation and option rows, title-case card headings, and pill controls
- Browser rows are now theme-proof flat settings rows with Noctalia selection
  treatment instead of GTK toggle buttons
- Welcome page now uses Noctalia-style grouped option cards instead of tiles
- Restyled chips, notices, slider value, and bottom-sheet activity drawer

* Tue Dec 29 2026 WeeCrag - 2.0.0-2
- Move the activity log into a fixed bottom overlay drawer so opening it no
  longer reflows the page and notices do not overlap the drawer controls

* Tue Dec 29 2026 WeeCrag - 2.0.0-1
- Redesign as a basic Welcome-screen app with Tweaks, Update, Updating Guide, LGL Loadout and First Browser tabs
- Add LGL System Loadout install-on-demand and browser catalog synced from LGL System Loadout 3.0.2-4
- Extend allowlisted helper with update, LGL install and browser install operations
- Document update/versionlock model and add third-party attribution

* Tue Dec 29 2026 WeeCrag - 1.0.0-1
- Initial KWE Welcome first-run app with opt-in app quick picks and DNF parallel download tuning
- Add allowlisted privileged helper, first-login autostart, ThemeWatcher and snapshot smoke test
