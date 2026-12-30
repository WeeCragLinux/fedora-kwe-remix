# Changelog

## 2.6.7 - 2026-12-30

- Rebrand user-facing name to Fedora KWEEMIX.


## 2.6.6 - 2026-12-30

- Update the Update tab, Updating Guide, confirmation dialog, activity log,
  and help/README docs to document the `kwe` wrapper for `remixctl`
  (`kwe update`, `kwe status`, `kwe lock`).


## 2.6.5 - 2026-12-29

- Update About wording for KWE System Loadout and list the C++20, GTK 4
  (gtkmm 4), and libadwaita stack.


## 2.6.4 - 2026-12-29

- Fix vertical clipping of the slider value numbers from 1–20.
- Repaint the slider value background fully to avoid leftover digit artifacts.


## 2.6.3 - 2026-12-29

- Remove Brave from the browser list.
- Improve label wrapping so long text, URLs and package names are not clipped.


## 2.6.2 - 2026-12-29

- Update the Updating Guide and help/README documentation for signed GitHub
  Releases updates and KWE System Loadout.
- Include `weecrag-system-loadout` in the version-locked package list.
- Point the About website at the WeeCragLinux GitHub repository.

## 2.6.1 - 2026-12-29

- Fix two-digit download slider value width.
- Use the KWE System Loadout icon and LOCAL REMIX REPO source chip on the
  System Loadout page.

## 2.6.0 - 2026-12-29

- Install KWE System Loadout on demand from the local remix DNF repository.
- Run `remixctl lock` after installation so the new app is version-locked.
- System Loadout section now offers Install System Loadout / Open System
  Loadout.

## 2.5.0 - 2026-12-29

- Renamed the LGL Loadout section to System Loadout.
- Opens the preinstalled KWE System Loadout app instead of installing upstream
  LGL System Loadout on demand.

## 2.4.0 - 2026-12-29

- Removed the app title bar/headerbar. The window is borderless; the primary
  action sits at the top-right of the content area, and Skip/menu buttons sit
  in the sidebar footer.
- Made the sidebar search field and navigation rows more compact to match
  Noctalia Settings.
- Applied the Noctalia palette background explicitly to the window, workspace,
  content pane, scroller, stack and page bodies so no system GTK background
  colour leaks through.

## 2.3.0 - 2026-12-29

- Follow the active Noctalia colour scheme at runtime with live reload:
  reads `~/.config/gtk-4.0/noctalia.css`, falls back to `gtk.css`, then
  `~/.local/share/color-schemes/noctalia.colors`, then the built-in fallback.
- Restyle the entire app to match Kinetic Settings / Noctalia: palette-driven
  surfaces, accent selections and primary actions, Kinetic-style cards,
  buttons, chips, sliders, headerbar, and activity bottom sheet.
- Bundle a custom Tabler-style symbolic SVG icon set in GResource and hicolor
  and use custom `wc-*-symbolic` names everywhere, removing dependency on
  system icon themes.
- Add palette parser unit tests and palette auto-reload.

## 2.2.0 - 2026-12-29

- Added **Wallpapers** section to clone or update fixed wallpaper repositories
  from TheBlackDon, LinuxGamerLife, and WeeCrag with git into
  `~/Pictures/Wallpapers/...` as the normal user, with output in the activity
  drawer.
- Added **Repositories** section to enable RPM Fusion Free, RPM Fusion Nonfree,
  and Terra through fixed allowlisted helper operations.
- Extended the privileged helper with `--enable-repo ID`, validated against
  the compiled repository catalog.
- Replaced KWE Welcome artwork with the KineticWE logo at all packaged sizes
  and in the GResource.
- Added git dependency and catalog tests for wallpaper sources and
  repositories.

## 2.1.0 - 2026-12-29

- Rebuilt the UI against the Noctalia Settings visual standard with Kinetic
  Settings-style page headers and top-right page actions.
- Flat inset cards with subtle borders, title-case card headings, and solid
  accent sidebar selection using accent foreground text.
- Replaced browser toggle buttons and sidebar toggle buttons with custom
  focusable rows so the desktop GTK button theme cannot restyle them.
- Browser options are flat settings rows with accent selection tint/bar.
- Welcome screen now uses grouped settings option cards instead of tiles.
- Restyled chips, notices, slider value, and bottom-sheet activity drawer.
- Removed monospace styling from card/sidebar headings and chips to match
  Noctalia typography.

## 2.0.0-2 - 2026-12-29

- Redesigned the window in the style of Noctalia Settings and Kinetic
  Settings: searchable left sidebar with grouped icon navigation, page
  headers with icon badges and subtitles, section cards, a slider for DNF
  parallel downloads, and flush grouped browser rows.
- Activity log now opens in a fixed-height bottom overlay drawer instead of
  being inserted into the page layout, so cards, buttons, and scroll position
  stay put while an operation runs.
- Notices are lifted above the open drawer so the log header and Hide button
  never overlap.
- Added Ctrl+F to focus the settings search field.

## 2.0.0 - 2026-12-29

- Redesigned KWE Welcome as a basic Welcome-screen app with five tabs:
  Tweaks, Update, Updating Guide, LGL Loadout, and First Browser.
- Added LGL System Loadout install-on-demand flow (not preinstalled).
- Added First Browser catalog synced from LGL System Loadout 3.0.2-4 with
  bundled icons, single selection, install and default-browser setup.
- Update tab runs `remixctl update`; Updating Guide explains normal DNF
  updates, `remixctl update`, version-locked remix packages, and stock/OGC
  kernel handling.
- Simplified Tweaks tab to DNF max parallel downloads (1–20).
- Extended privileged helper with allowlisted update, LGL install, and browser
  install operations; removed gaming app catalog operations.
- Added third-party attribution for LGL browser icons and app icon.

## 1.0.0 - 2026-12-29

- Initial WeeCrag KWE Welcome app for Fedora KWEEMIX.
- First-login autostart popup with opt-in gaming/content app quick picks.
- DNF `max_parallel_downloads` 1–20 setting.
- Allowlisted privileged helper using `pkexec`, `Gio::Subprocess` and atomic
  `/etc/dnf/dnf.conf` replacement.
- Standard-compliant GTK 4 / libadwaita C API UI, ThemeWatcher, Help, About,
  settings, notices, title-bar modes, snapshot smoke test and RPM packaging.
