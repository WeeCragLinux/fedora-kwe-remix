# KWE Welcome

**First-login setup helper for Fedora KWEEMIX.**

KWE Welcome is a Noctalia Settings-style welcome app built to the WeeCrag GTK desktop
application standard. It opens on a Welcome screen with a searchable sidebar
navigation and provides seven sections:

- **Tweaks** — DNF `max_parallel_downloads` (1–20)
- **Repositories** — enable RPM Fusion Free, RPM Fusion Nonfree, and Terra
- **Update** — runs `kwe update` (the `remixctl` wrapper) with a live activity log
- **Updating Guide** — explains normal DNF updating vs `kwe update` / `remixctl update`,
  version-locked remix packages, and the stock/OGC kernel split
- **System Loadout** — installs `weecrag-system-loadout` on demand from the local remix repo (not preinstalled)
- **First Browser** — select, install, and set a default browser from the
  browser list synced from LGL System Loadout 3.0.2-4
- **Wallpapers** — clone/update TheBlackDon, LinuxGamerLife, and WeeCrag
  wallpaper repositories with git into `~/Pictures/Wallpapers/...`

The current package release is **2.6.7-1**.

## Naming

- Display name and window title: **KWE Welcome**
- Wordmark: **KWE WELCOME**
- Application ID: `com.weecrag.kwe-welcome`
- Binary / package / icon / config name: `weecrag-kwe-welcome`
- GResource prefix: `/com/weecrag/kwe-welcome/`
- C++ namespace: `weecrag`
- CSS prefix: `wc-` classes and `wc_` colours
- Build/env prefix: `WEECRAG_KWE_WELCOME_*`

This is the LGL GTK application standard adapted to the WeeCrag naming scheme.

## Update model explained in the app

- `dnf upgrade` updates Fedora packages, dependencies, the stock fallback
  kernel, and user-installed apps (LGL, browsers, Steam, etc.).
- Version-locked remix packages are skipped by normal DNF:
  - `fedora-kwe-remix-release`, `-wallpapers`, `-desktop`, `-kernel`,
    `-grub-theme`
  - `weecrag-kwe-welcome`, `weecrag-system-loadout` (when installed)
  - `kineticwe`, `kineticwe-noctalia`, `kineticwe-greeter`,
    `xdg-desktop-portal-kwe`
  - `kernel-ogc`, `kernel-ogc-core`, `kernel-ogc-modules`,
    `kernel-ogc-devel` (if installed)
- `kwe update` (the `kwe` wrapper for `remixctl update`) does everything
  normal DNF does for updating, updates Flatpak apps when installed, and then
  applies a newer signed remix update from GitHub Releases if the maintainer
  has published one. `kwe` forwards all arguments to `/usr/bin/remixctl`.
- Stock Fedora kernel packages are not version-locked and update through both
  DNF and `kwe update`.
- The signed update manifest is verified with minisign before any locked package
  is touched; draft releases are ignored until published.

The ISO enforces these version locks and includes this app as
`weecrag-kwe-welcome`.

## First Browser catalog

The browser list and icons are synced from LGL System Loadout 3.0.2-4 under
its MIT license (`LICENSES/LGL-System-Loadout-MIT.txt`). Browser names and
logos remain trademarks of their respective owners.

Chromium-based: Vivaldi, Helium, Chromium, Microsoft Edge, Google
Chrome.

Mozilla-based: Firefox, LibreWolf, Waterfox, Zen, Floorp.

Install sources mirror LGL System Loadout:

- Fedora DNF: Firefox, Chromium
- Vendor repos: Vivaldi, Microsoft Edge
- COPR: Helium (`imput/helium`)
- Flatpak/Flathub: Google Chrome, LibreWolf, Waterfox, Zen, Floorp

## Security and privacy

See `docs/secure-design.md`. In short:

- The UI runs as the user; privileged work runs only in
  `weecrag-kwe-welcome-helper` via `/usr/bin/pkexec`.
- The helper accepts exactly one allowlisted operation per invocation:
  `--apply --parallel-downloads N`, `--update-system`, `--install-lgl`,
  `--install-browser ID`, or `--enable-repo ID` (fixed catalog IDs only).
- Browser IDs are validated against the compiled catalog; repository URLs,
  COPR names, package names, and Flatpak IDs are fixed constants. No shell
  execution.
- `/etc/dnf/dnf.conf` is edited atomically with symlink/size checks.
- Operations run under a non-blocking `/run/lock/weecrag-kwe-welcome.lock`,
  with argument validation before root actions, bounded command timeouts, and
  structured log output.
- Wallpaper cloning/updating runs as the normal user with git and fixed
  argument vectors; no root is requested.
- No telemetry and no background service. Settings live in
  `$XDG_CONFIG_HOME/weecrag-kwe-welcome/settings.ini` (0600 in a 0700 folder).

## Build and test

All builds run inside the `devbox` distrobox:

```bash
distrobox enter devbox -- bash -lc 'cd /home/Crag/fedora-kwe-remix/apps/weecrag-kwe-welcome && make test'
```

Build the source archive, SRPM and binary RPM:

```bash
distrobox enter devbox -- bash -lc 'cd /home/Crag/fedora-kwe-remix/apps/weecrag-kwe-welcome && make rpm'
```

The spec builds with `%cmake -DBUILD_TESTING=ON`, runs `%ctest`, validates the
desktop and metainfo files, and installs the hicolor icons.

## Test on a system before image integration

```bash
sudo dnf reinstall ./weecrag-kwe-welcome-2.6.7-1.fc45.x86_64.rpm
weecrag-kwe-welcome --autostart
```

To replay the first-run popup, delete
`~/.config/weecrag-kwe-welcome/settings.ini`.

On Fedora KWEEMIX images with `remixctl`, `kwe`, and the versionlock work
installed, the Update section runs `kwe update` (which forwards to
`remixctl update`). On an older test system it runs the installed `remixctl`
version; the guidance text describes the next-ISO model.

## Standards compliance and deviations

Implemented per `gtk-desktop-application-standard.md`:

- gtkmm 4 ≥ 4.20, C++20, libadwaita C API only for `adw_init()` and
  `AdwStyleManager`.
- Root `CMakeLists.txt` adds `gtk/`; widget-free `gtk/src/core/` with GLib tests
  for settings, theme, DNF config, browser catalog and helper arguments.
- GResource-bundled stylesheet, app/LGL/browser icons and `HELP.md`.
- `ThemeWatcher` with live `gtk.css` reload, debounce, import watches,
  no-portal fallback, desktop mono font override, `.dark` and change signal.
- Standard colours, cards, chips, notices, header bar, menus, title-bar modes,
  shortcuts, About, Help, snapshot smoke test.
- Kinetic Settings / Noctalia visual rebuild with a live palette resolver:
  reads the active Noctalia colour scheme (`gtk-4.0/noctalia.css`, with
  `gtk.css` and `color-schemes/noctalia.colors` fallbacks) and reloads when
  it changes. Searchable sidebar, solid accent selection, flat inset cards,
  custom non-button rows, Kinetic-style controls, and a bottom-sheet activity
  drawer. All UI icons are bundled symbolic SVGs and do not depend on the
  system icon theme.

Documented deviations / deferred pieces:

- The app is built and released from the root Fedora KWEEMIX repo and its
  GitHub Actions workflows; it does not have a separate GitHub repo/COPR.
- About uses WeeCrag as author and the WeeCragLinux remix repository as project
  page; it omits LGL YouTube/Ko-fi support links because this is a WeeCrag app.
- Signed GitHub Releases update support and versionlock tooling are delivered
  by the root remix repo; the Update section runs `kwe update` (the `kwe`
  wrapper for `remixctl update`).
