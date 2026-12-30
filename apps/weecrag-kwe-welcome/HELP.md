# KWE Welcome Help

KWE Welcome is the first-login setup helper for Fedora KWEEMIX. It opens on
a Welcome screen with buttons for the things that are useful on a fresh
install. Nothing is changed until you choose an action and confirm it.

Use the sidebar sections or the buttons on the Welcome screen to open a
section. Use the search box at the top of the sidebar to filter settings, and
the back button in a section to return to Welcome.

## Tweaks

**Maximum parallel downloads** sets `max_parallel_downloads` in
`/etc/dnf/dnf.conf`, from 1 to 20. The page shows the current file value and
the selected value. Use **Apply** at the top right of the page, confirm, and authenticate
through polkit to save the change.

## Repositories

The **Repositories** section can enable three optional repositories:

- **RPM Fusion Free**
- **RPM Fusion Nonfree**
- **Terra**

Use **Enable** on a row, confirm, and authenticate through polkit. KWE Welcome
installs the official release package and signing keys for the selected
repository. Enabling a repository does not install any packages from it.

## Update

**Run Update** runs `sudo kwe update` (the `kwe` wrapper for `remixctl update`)
after confirmation and polkit authentication. It performs:

1. Normal DNF package, dependency, stock-kernel, and user-app updates.
2. Flatpak updates when Flatpak is installed.
3. Any remix update published by the remix maintainer on top.

Output appears in the activity log. Reboot if a kernel, driver, or system
library was updated. KWE Welcome does not reboot for you.

Remix-managed packages are version-locked. Normal `dnf upgrade` updates Fedora
and apps, but never moves KineticWE, `kernel-ogc*`, or Fedora KWEEMIX
packages. Only `kwe update` (or `remixctl update`) can apply a newer remix
update published by the maintainer on GitHub Releases. It verifies the minisign
signature and RPM hashes before installing, then re-applies version locks.
Draft releases are not visible until the maintainer publishes them.

`kwe` is installed by `fedora-kwe-remix-kernel` and forwards all arguments to
`/usr/bin/remixctl`, so `sudo kwe update`, `sudo kwe status`, and
`sudo kwe lock` are equivalent to the `remixctl` commands.

## Updating Guide

The **Updating Guide** section explains the difference between normal DNF updates
and `kwe update` / `remixctl update`, lists the version-locked remix packages,
and describes how stock Fedora kernels and `kernel-ogc` are handled.

## System Loadout

KWE System Loadout is not preinstalled in Fedora KWEEMIX. Use the header
action on the **System Loadout** section to install `weecrag-system-loadout`
from the local remix DNF repository. Once installed, the header action changes
to **Open System Loadout**, and the package is version-locked and updated
through signed remix updates.

## First Browser

The **First Browser** section lists browsers synced from LGL System Loadout
3.0.2-4, grouped into Chromium-based and Mozilla-based browsers. Select one
card and use the header action to install it. After installation KWE Welcome
tries to set it as the default handler for web links.

- Browsers are normal user apps and update through DNF or Flatpak.
- Flatpak browsers install Flatpak and the Flathub remote automatically if
  needed.
- Vendor-repository browsers add their official repository before installing.
- Already-installed browsers show `INSTALLED`; selecting one lets you set it as
  the default browser again.

## Security and privacy

The app runs as your normal user. Privileged work runs only in the small
allowlisted helper through polkit. The helper accepts only fixed operations:
DNF download setting, system update, System Loadout install, and the allowlisted browser
installations. It does not accept arbitrary package names, repository URLs, or
shell commands.

KWE Welcome has no telemetry and no background update service. Preferences are
stored in `$XDG_CONFIG_HOME/weecrag-kwe-welcome/settings.ini` with private
permissions.

## Keyboard shortcuts

- **Ctrl+Q** - quit
- **Alt** (tap) - open or close the main menu
- **F10** - open the main menu
- **F1** - open this help
- **Ctrl+F** - focus the settings search box
- **Escape** - close the help window or a dialog

## Wallpapers

The **Wallpapers** section can clone optional wallpaper repositories from
TheBlackDon, LinuxGamerLife, and WeeCrag into `~/Pictures/Wallpapers/<name>`.
Use **Clone** on a row; once cloned the action becomes **Update**. Cloning and
updating run as your normal user with git, need no polkit authentication, and
show output in the activity drawer. git is preinstalled on Fedora KWEEMIX.
