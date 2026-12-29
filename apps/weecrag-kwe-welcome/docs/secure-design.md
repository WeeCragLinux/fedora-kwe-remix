# Security Design Review: KWE Welcome

## Feature Description

KWE Welcome is a first-login user-facing desktop app for Fedora KWE Remix. It
opens on a Welcome screen and provides five basic areas:

- **Tweaks** — DNF `max_parallel_downloads` (1–20).
- **Update** — runs `/usr/bin/remixctl update` after confirmation and admin
  authentication.
- **Updating Guide** — read-only explanation of updating and version locking.
- **System Loadout** — optionally installs `weecrag-system-loadout` from the
  local remix DNF repository and runs `remixctl lock` afterward.
- **First Browser** — choose one browser from a catalog synced from LGL System
  Loadout and install it from the browser's fixed upstream source, then set
  the user's default web handlers.
- **Repositories** — optionally enable RPM Fusion Free, RPM Fusion Nonfree, or
  Terra from a fixed compiled catalog of repository IDs.
- **Wallpapers** — optionally clone or update fixed wallpaper repositories
  (TheBlackDon, LinuxGamerLife, WeeCrag) as the normal user with git into
  `~/Pictures/Wallpapers/...`.

The app writes a per-user completion marker after the first-run dialog is
completed or skipped. A per-user XDG autostart entry seeded from
`/etc/skel/.config/autostart/com.weecrag.kwe-welcome.desktop` (KineticWE /
Noctalia reads `~/.config/autostart`) only launches the unprivileged app; it
never performs privileged work automatically. The kickstart `%post` also seeds
the entry for users created during installation.

## Assets Affected

- User preference file
  `$XDG_CONFIG_HOME/weecrag-kwe-welcome/settings.ini`.
- User MIME handler associations (`~/.config/mimeapps.list`) when setting a
  browser as default.
- `/etc/dnf/dnf.conf` (`max_parallel_downloads`, 1–20).
- Installed RPM and Flatpak packages: LGL System Loadout and the selected
  browser, plus their dependencies and Flatpak runtime.
- Repository configuration added for a selected browser's fixed upstream
  source: Brave, Vivaldi, Microsoft Edge, Helium COPR, and the system Flathub
  remote (adding Flatpak itself if absent).
- DNF cache/history and Flatpak system installation state.
- Autostart desktop entry and graphical desktop session.
- `pkexec`/polkit authentication and the privileged helper process.
- Network connections made by DNF, `remixctl`, curl (fixed repo definitions),
  and Flatpak.
- Installed binaries, helper, desktop/metainfo/icon files, GResource assets.
- User wallpaper checkouts under `~/Pictures/Wallpapers/<fixed folder>`.
- System repository definitions and signing keys added by enabling RPM Fusion
  Free, RPM Fusion Nonfree, or Terra.

## Trust Boundaries

1. **UI → core logic:** page state, selected browser ID and download value are
   validated before any process is launched.
2. **UI → privileged helper via `pkexec`:** exactly one fixed operation crosses
   this boundary: parallel-download setting, system update, LGL install,
   browser install by allowlisted ID, or repository enable by allowlisted ID.
   The helper re-validates everything.
3. **Helper → external programs (`dnf`, `rpm`, `flatpak`, `curl`,
   `remixctl`):** fixed absolute executable paths, fixed argument vectors, no
   shell, no caller-supplied URLs/package names, bounded timeouts.
4. **User-level wallpaper cloning:** the UI runs git directly as the normal user
   with fixed catalog URLs and `~/Pictures/Wallpapers/<fixed folder>`
   destinations; no shell, no caller-supplied path or URL, and no root.
5. **Remix update manifest/repository (future):** trusted only through the
   configured signed remix update source with pinned verification key; the
   initial next-ISO versionlock code leaves remix updates locked while the
   source is unconfigured.
6. **User config file → app:** `settings.ini` is untrusted input; size capped,
   malformed values fall back to defaults, save failure is non-fatal.
7. **Autostart → app:** launches as the normal user; opens welcome UI only when
   the marker is absent; never invokes the helper automatically.
8. **Package repositories → package managers:** TLS, metadata, and package
   signature checks remain with DNF/Flatpak. For browser vendor repositories
   the helper downloads fixed official repository definitions over HTTPS, adds
   them with DNF, and then installs the fixed allowlisted package.

## Threat Considerations

### Malicious input

- Helper arguments are parsed strictly and accept exactly one operation.
  Unknown options, missing/extra values, out-of-range downloads, duplicate or
  unknown browser IDs, old app IDs, or combinations are rejected before any
  root action. Tests cover rejections.
- The compiled browser catalog contains fixed package names, Flatpak IDs,
  COPR project, and repository URLs; the caller can only pass a catalog ID.
- The repository enable operation accepts only compiled repository IDs
  (`rpmfusion-free`, `rpmfusion-nonfree`, `terra`). The helper maps IDs to
  fixed official release packages for the installed Fedora release and
  rejects unknown IDs, URLs, or extra arguments.
- Wallpaper clone/update accepts only compiled source IDs; URLs and
  `~/Pictures/Wallpapers/<folder>` destinations come from the catalog. git is
  invoked directly with fixed argument vectors and refuses to overwrite a
  non-git destination folder.
- Browser repo download uses a fixed HTTPS URL, fixed temp filename, and a
  unique `g_dir_make_tmp` directory cleaned up after use. The allowed browser
  ID selects the URL; no URL comes from the caller.
- DNF config parsing caps input at 512 KiB. The root helper refuses symlinks
  and non-regular `/etc/dnf/dnf.conf`, writes a temp file in the same
  directory, fsyncs, and atomically renames. Values are validated 1–20.
- User settings load caps size at 64 KiB; malformed KeyFiles fall back to
  defaults. Stored data is not trusted.
- Desktop IDs for setting default browser come from the compiled catalog and
  must resolve through `Gio::DesktopAppInfo`; failures are reported and the
  install is not rolled back.

### Command Failure

- Missing `pkexec` or helper is detected before launch and reported as a
  negative notice; no changes occur.
- `pkexec` cancellation/failure is distinguished from helper execution.
- Every helper command runs through `Gio::Subprocess` with stdout/stderr
  capture and a timeout. Non-zero exits, timeouts, missing binaries, and partial
  failures produce per-step status and output in the log. A failed step does
  not report success; helper returns non-zero and emits `DONE failed`.
- Vendor repo setup failing stops that browser install (fail-safe). Flatpak
  install failing stops that browser install. LGL/update failures leave the
  app usable and log the error.
- `/etc/dnf/dnf.conf` replacement is atomic so interruption cannot leave a
  partially written configuration.

### Feature Misuse

- Nothing runs automatically at login; the popup only displays UI. Privileged
  work requires explicit navigation, confirmation dialog, and polkit auth.
- The helper holds `/run/lock/weecrag-kwe-welcome.lock` with a non-blocking
  exclusive lock, rejecting concurrent privileged operations.
- Repeated Downloads Apply is idempotent (already-matching value is skipped).
  Repeated LGL/browser installs and repository enables detect installed
  packages and skip them.
  Browser default setting only writes the user's own MIME associations.
- No version-locked remix package can be updated through this app; only
  `remixctl update` applies a published remix update (implemented with the
  next ISO versionlock/manifest work).
- Sensitive information is not logged; output is limited to command output and
  operation status. Log output is capped in the UI (400 lines / helper line
  length 1000).

## Security Requirements

| Principle | Implementation |
|---|---|
| Least privilege | UI runs as the user. Root is requested only for fixed helper operations via `pkexec`. No root daemon/socket. |
| Allow lists | Helper accepts fixed operations and browser IDs from compiled catalog; fixed repo URLs, packages, app IDs. |
| Input validation | Helper args, DNF value, browser ID, DNF config, settings, and default-browser desktop IDs validated at boundaries. |

## Privileged Operations Checklist

- [x] GUI does not run as root
- [x] Privileged functionality isolated in helper
- [x] Commands and operations allow-listed
- [x] Shell execution avoided (explicit program + argv arrays)
- [x] Inputs validated
- [x] Fail-safe behaviour
- [x] Structured logging of operation requested, commands, result/failure

## Review Process

- [x] Design document written
- [x] Assets affected identified
- [x] Trust boundaries defined
- [x] Misuse scenarios considered
- [x] Least privilege confirmed
