# Fedora KWE Remix

A minimal, reproducible **Fedora 45 Remix** built around:

- **KineticWE** (`theblackdon/kwee` COPR) as the Wayland desktop and greeter
- the **OGC kernel** packaged as the separate `kernel-ogc*` family
- **KWE Welcome** (`weecrag-kwe-welcome`), the first-login helper with Tweaks,
  Repositories, Update, Updating Guide, KWE System Loadout install/open,
  First Browser, and Wallpapers sections in a live Noctalia-palette sidebar
- **KWE System Loadout** (`weecrag-system-loadout`), the WeeCrag fork of LGL
  System Loadout with KWE/Noctalia theming, an OBS Studio Flatpak tab and
  plugins, LGL-Luciole, and a cleaned-up catalog; installable on demand from
  the persistent local remix repository
- **git and fastfetch preinstalled**: git for wallpaper clones, fastfetch with
  the remix default config shown on interactive terminal launch (bash/fish)
- a custom **GRUB theme** adapted from Elegant GRUB2 Themes, matching the
  remix wallpaper, using a dithered lossless PNG background and 32-bit modes

The remix intentionally ships **only the desktop environment and remix glue**.
Steam, Helium, Discord, ProtonPlus, Lutris, Heroic, MangoHud, OBS, browsers,
KWE System Loadout itself, and every other application are installed later by
the user.

> Status: personal test build. There is no public remix repository yet and no
> update daemon or performance/scheduler toggle. Remix-managed packages are
> version-locked; ordinary `dnf upgrade` updates Fedora, the stock kernel, and
> user apps, while `remixctl update` is the path for remix updates when a
> published update source is configured.

## Current artifact

```text
out/iso/fedora-kwe-remix-45-x86_64.iso
out/iso/fedora-kwe-remix-45-x86_64.iso.sha256
```

The ISO is based on the official `Fedora-Everything-netinst-x86_64-45-1.4.iso`.
It is still an **online netinstall**: the VM or machine needs network access
during installation for Fedora dependencies. The OGC kernel itself is already
included in the ISO.

## What the ISO contains

- Official Fedora 45 Everything installer and Fedora network repositories.
- A local `/kwe-remix-repo` embedded in the ISO with:
  - remix packages:
    - `fedora-kwe-remix-release`
    - `fedora-kwe-remix-wallpapers`
    - `fedora-kwe-remix-desktop`
    - `fedora-kwe-remix-kernel`
    - `fedora-kwe-remix-grub-theme`
    - `weecrag-kwe-welcome`
  - `weecrag-system-loadout` (locked after on-demand installation)
  - `kernel-ogc*` packages, repackaged from the verified OGC Fedora 45 binary
    RPMs:
    - `kernel-ogc` (meta; installs core + modules)
    - `kernel-ogc-core`
    - `kernel-ogc-modules`
    - `kernel-ogc-devel` (optional; not installed by the ISO)
  - COPR packages:
    - `kineticwe`, `kineticwe-noctalia`, `xdg-desktop-portal-kwe`,
      `kineticwe-greeter` (installed and version-locked)
    - `lgl-system-loadout` (present in the local repo but **not preinstalled**;
      KWE Welcome installs it on demand from the configured LGL COPR)
- `kickstart/fedora-kwe-remix.ks`, which installs:
  - `@core`
  - stock Fedora `kernel` (fallback, not version-locked)
  - `kernel-ogc`
  - the six remix packages above

The ISO does **not** contain Steam, Helium, Discord, ProtonPlus, Flatpak app
sets, RPM Fusion, CachyOS packages, `kernel-devel-matched`, or the OGC
`kernel-headers`/tools/perf subpackages.

## Kernel family split

The OGC kernel is deliberately **not** named `kernel`:

```text
Stock Fedora:   kernel, kernel-core, kernel-modules, kernel-devel, ...
OGC:            kernel-ogc, kernel-ogc-core, kernel-ogc-modules, kernel-ogc-devel
```

This is the fix for the update loop where `kernel-devel-matched` kept flipping
between Fedora and OGC versions:

- Different package names mean different DNF install-only groups.
- `dnf upgrade` updates stock Fedora packages only. It never replaces or
  prunes `kernel-ogc*`.
- `kernel-ogc*` is a separate install-only family. A future OGC update can be
  installed alongside the previous OGC kernel and the stock kernel.
- `kernel-devel-matched` is not part of the OGC family at all. Fedora's own
  meta package may exist independently; it is never pulled back to OGC.
- Both kernels remain selectable in GRUB.
- The default is **OGC**. The ISO kickstart re-asserts the OGC default after
  Anaconda's bootloader stage, and the boot-time
  `fedora-kwe-remix-kernel-default.service` keeps the newest
  `/boot/vmlinuz-*-ogc*` entry as default on every boot.

`kernel-ogc*` is currently a **binary repackaging** of OGC's verified Fedora 45
artifact. The package payload and kernel-install scriptlets match the upstream
OGC packages, with the package family renamed and the shared
`kernel-devel-matched` package omitted.

## GRUB theme

`fedora-kwe-remix-grub-theme` installs a 2560x1440 GRUB theme adapted from
[Elegant GRUB2 Themes](https://github.com/vinceliuice/Elegant-grub2-themes)
(vinceliuice), Float / right / dark variant:

- deep navy left panel, clean rounded wallpaper card on the right;
- lossless dithered `background.png` to avoid gradient banding;
- champagne-gold selection pill, Noto Sans fonts, static footer hints and a
  countdown label;
- themed GRUB configuration via `/etc/default/grub` (`GRUB_THEME` and
  `GRUB_GFXMODE="2560x1440x32,1920x1080x32,1280x800x32,2560x1440,1920x1080,1280x800,auto"`);
- a BLS title helper (`/usr/libexec/fedora-kwe-remix/retitle-bls`) and
  kernel-install plugin (`/etc/kernel/install.d/99-fedora-kwe-remix-title.install`)
  that keep menu labels short, e.g. `Fedora KWE Remix — OGC kernel 7.3.9`,
  `Fedora KWE Remix — stock kernel 7.3.11`, and `Fedora KWE Remix — rescue`;
- `/usr/libexec/fedora-kwe-remix/configure-grub-theme`, used by package
  scriptlets and the kickstart `%post`.

The theme is based on Elegant GRUB2 Themes and is distributed under
GPL-3.0-only; Noto Sans is Apache-2.0. Attribution and license texts are
installed in `/usr/share/licenses/fedora-kwe-remix-grub-theme/`. The background
is generated from the remix wallpaper and inherits its redistribution terms.

The layout is tuned for 2560x1440 (and 4K displays through the 2560x1440 mode
preference) and also fits full kernel labels and all four menu entries at
1920x1080 with smaller Noto Sans entry fonts and a compact selection pill.

The theme's static assets are checked in under
`packages/fedora-kwe-remix-grub-theme/theme/`; maintainers can regenerate them
from the wallpaper inside devbox with:

```bash
distrobox enter devbox -- python3 scripts/build-grub-theme-assets.py
```

## KWE Welcome

`weecrag-kwe-welcome` is a GTK 4 app with a live Noctalia colour-scheme resolver,
bundled symbolic icons, a borderless window, and a compact settings sidebar. It
opens on a Welcome landing screen with seven sections:

- **Tweaks** — DNF `max_parallel_downloads` (1–20)
- **Repositories** — enable RPM Fusion Free, RPM Fusion Nonfree, and Terra
- **Update** — runs `remixctl update` through the privileged helper with a
  confirmation dialog and activity log
- **Updating Guide** — explains normal DNF updating, `remixctl update`,
  version-locked remix packages, and the stock/OGC kernel split
- **System Loadout** — installs `weecrag-system-loadout` on demand from the
  local remix DNF repository (and version-locks it), or opens it when installed
- **First Browser** — 11 browser choices synced from LGL System Loadout
  3.0.2-4 with bundled icons, installs from the matching fixed source, and sets
  the default browser handler
- **Wallpapers** — clones/updates TheBlackDon, LinuxGamerLife, and WeeCrag
  wallpaper repositories into `~/Pictures/Wallpapers/` as the user with git

The helper only accepts fixed allowlisted operations (DNF download setting,
system update, System Loadout install, repository enable by fixed ID, or
browser ID). Nothing changes until the user confirms and authenticates through
polkit. The app autostarts once per user on first graphical login via the
per-user XDG autostart entry seeded from
`/etc/skel/.config/autostart/com.weecrag.kwe-welcome.desktop`.

## KWE System Loadout

`weecrag-system-loadout` is the WeeCrag fork of LGL System Loadout 3.0.2-4
(MIT, attribution preserved). It is installed on demand from the local remix
repository embedded in `fedora-kwe-remix-release` and opens as **KWE System
Loadout**. Changes from upstream include:

- KWE/Noctalia live palette, borderless window, compact sidebar, and
  Kinetic-style controls, with bundled/generated icons
- removed CachyOS Kernel, Browsers, ProtonUp-Qt, FilmCraft, SoundCraft, and
  all LGL's Choice tags
- Audacity installed from Fedora (`audacity`), not AppImage
- dedicated **OBS Studio** Flatpak tab with 10 Flatpak plugins
- **LGL-Luciole** under Essentials → File Managers

## fastfetch

`fastfetch` is preinstalled. The default config from
`/etc/skel/.config/fastfetch/config.jsonc` is seeded for users created during
installation, and interactive terminal launches run it once per session:

- bash: `/etc/skel/.bashrc.d/90-fastfetch.sh`
- fish: `/etc/skel/.config/fish/functions/fish_greeting.fish`

## Install experience

Boot the ISO in a UEFI VM or on the target machine with Secure Boot **off** and
network access.

The kickstart contains **no storage, bootloader, language, timezone, network,
root-password, or user commands**. Anaconda stays interactive:

- the normal language and hub screens appear;
- **Installation Destination** reports "Kickstart insufficient" and opens the
  normal manual partitioning flow;
- **Root Account** and **User Creation** remain available;
- **Time & Date**, **Network & Host Name**, and **Software Selection** remain
  available.

The kickstart only runs a small `%post` after installation to retitle the BLS
boot entries, install the GRUB theme settings, regenerate `grub.cfg`, make the
OGC kernel the initial GRUB default, and apply remix version locks. It does not
partition disks or create users.

On first boot, KWE Welcome opens once as a first-login popup. KineticWE Greeter
starts and the installed system is already running from the ISO's
`kernel-ogc*` packages. There is no first-boot OGC download.

## Desktop and wallpaper

- Session: **KineticWE** (KWin fork + Noctalia), `theblackdon/kwee` COPR.
- Greeter: **Noctalia Greeter** via greetd, configured non-interactively by
  `fedora-kwe-remix-desktop`. Its packaged tmpfiles rule is overridden so
  `/var/lib/noctalia-greeter` stays owned by the `greeter` account.
- Default wallpaper: the user-supplied 2560x1440 image, installed as
  `/usr/share/wallpapers/fedora-kwe-remix/default.png`.
- Desktop defaults for new users:
  `/etc/skel/.config/noctalia-kwe/90-fedora-kwe-remix.toml` sets the wallpaper
  and enables Noctalia's built-in polkit agent (needed by LGL and other
  privileged apps). KineticWE's Noctalia uses the `noctalia-kwe` config dir.
- Greeter defaults: `/var/lib/noctalia-greeter/greeter.toml` declares the
  KineticWE session and the same wallpaper. On a VM without GPU-accelerated GL
  the greeter compositor falls back to pixman and shows a solid background
  instead of the shader wallpaper; the desktop wallpaper still renders.

The wallpaper is **not** covered by the repository's MIT license unless you
say otherwise. Confirm redistribution rights before publishing an ISO.

## App installs through KWE System Loadout

KWE System Loadout is **not preinstalled**. Open **KWE Welcome → System
Loadout** and choose **Install System Loadout** when you need it. It installs
offline from the persistent local remix repository at
`/usr/share/fedora-kwe-remix/repo` and is version-locked by `remixctl` after
installation.

Once installed, launch **KWE System Loadout** from the desktop or KWE Welcome.
The catalog includes Essentials (Dolphin, Nemo, LGL-Luciole, terminals, Wi-Fi),
Gaming (Steam, Lutris, Heroic, Faugus, ProtonPlus, etc.), Content Creation
(Audacity from Fedora, yt-dlp), OBS Studio with its Flatpak plugins, GPU
drivers, codecs, repositories, development tools, virtualisation, toolkit apps,
and communication/productivity apps.

KWE System Loadout is install-only; updates follow DNF/Flatpak or the remix
update model for version-locked remix packages. KWE Welcome's **First Browser**
section remains independent so a browser can be installed without loadout.

## Updating and version locks

```bash
sudo dnf upgrade --refresh     # Fedora, stock kernel, LGL, browsers, user RPM apps
flatpak update                 # installed Flatpak apps
sudo remixctl update           # everything normal DNF does + Flatpak + published remix updates
sudo remixctl status           # running/default kernel, packages, locked remix packages
sudo remixctl lock             # reapply version locks (normally done by install %post)
# KWE Welcome's Update section calls the same 'remixctl update' command
```

### Version-locked remix packages

These packages are pinned to the remix-tested versions by
`/etc/dnf/versionlock.toml`:

- `fedora-kwe-remix-release`, `fedora-kwe-remix-wallpapers`,
  `fedora-kwe-remix-desktop`, `fedora-kwe-remix-kernel`,
  `fedora-kwe-remix-grub-theme`
- `weecrag-kwe-welcome`
- `kineticwe`, `kineticwe-noctalia`, `kineticwe-greeter`,
  `xdg-desktop-portal-kwe`
- `kernel-ogc`, `kernel-ogc-core`, `kernel-ogc-modules`, and
  `kernel-ogc-devel` if installed

Normal `dnf upgrade` updates Fedora packages, dependencies, the **stock Fedora
kernel** (deliberately not locked), LGL/browsers/user apps, but skips the locked
remix packages. Only `remixctl update` can apply a newer remix package set
published by the remix maintainer. The signed GitHub Releases update source is
not configured yet in this test build, so locked remix packages stay at the
ISO-shipped versions while normal Fedora, stock kernel, and app updates
continue.

- `remixctl update` does **not** download the OGC kernel from an OCI artifact.
- There is no first-boot OGC service, update daemon, or OGC OCI fetch helper in
  the installed system.
- `remixctl kernel update` remains a placeholder until the remix update source
  is published.
- See `docs/updating.md` for details.

## Build pipeline

The OGC pipeline is:

```text
scripts/fetch-ogc-rpms.py
  verify OGC cosign signature + manifest digest -> skopeo copy -> cache 4 RPMs
scripts/build-ogc-rpms.sh
  extract the 4 OGC RPMs -> build unique kernel-ogc* RPMs
scripts/build-rpms.sh
  build the remix RPMs (release, wallpapers, desktop, kernel, GRUB theme,
  and weecrag-kwe-welcome)
scripts/build-iso.sh
  embed all RPMs in /kwe-remix-repo -> mkksiso -> rebuild EFI image -> ISO
scripts/validate.sh
  validate kickstart, RPM split, ISO contents, EFI, md5
scripts/write-manifest.sh
  record ISO + package + OGC provenance in manifests/fedora-kwe-remix.lock
```

`fetch-ogc-rpms.py` uses the cosign binary in `build/cache/bin/cosign` (pinned
SHA-256) and the GitHub Actions OIDC identity in
`packages/fedora-kwe-remix-ogc-kernel/source.json`.

## Repository layout

```text
fedora-kwe-remix/
├── build.sh                 # host wrapper; every build runs inside devbox
├── Makefile                 # optional equivalent targets
├── apps/weecrag-kwe-welcome/  # KWE Welcome GTK app source, tests, packaging, secure design
├── apps/weecrag-system-loadout/ # KWE System Loadout fork (LGL System Loadout MIT)
├── kickstart/fedora-kwe-remix.ks
├── packages/
│   ├── fedora-kwe-remix-release/
│   ├── fedora-kwe-remix-wallpapers/
│   ├── fedora-kwe-remix-desktop/
│   ├── fedora-kwe-remix-kernel/
│   ├── fedora-kwe-remix-grub-theme/  # Elegant-based GRUB theme, assets, helpers
│   └── fedora-kwe-remix-ogc-kernel/
├── src/remixctl/remixctl
├── scripts/
│   ├── devbox-setup.sh
│   ├── fetch-inputs.sh
│   ├── fetch-ogc-rpms.py
│   ├── build-rpms.sh
│   ├── build-ogc-rpms.sh
│   ├── build-grub-theme-assets.py  # optional asset regeneration
│   ├── build-iso.sh
│   ├── validate.sh
│   └── write-manifest.sh
├── manifests/fedora-kwe-remix.lock
├── tests/
│   ├── vm-automated.ks      # TEST ONLY, never shipped in the ISO
│   └── validate-kickstart.sh
└── docs/
```

## Building inside devbox

Builds are **not** run on the host. The scripts refuse to run unless
`/run/.containerenv` and `/etc/fedora-kwe-remix-devbox` exist.

```bash
./build.sh setup      # one-time devbox tooling + COPR repos
./build.sh fetch      # Fedora Everything ISO + COPR RPMs + cosign/OGC RPMs
./build.sh iso        # remix RPMs + kernel-ogc RPMs + ISO
./build.sh validate   # checks kickstart, RPMs, ISO, EFI, md5
./build.sh manifest   # writes manifests/fedora-kwe-remix.lock
```

If `make` is available, use `make setup`, `make fetch`, `make iso`,
`make validate`, and `make manifest`.

The ISO build uses `mkksiso --skip-mkefiboot` followed by an mtools/xorriso EFI
rebuild because loop devices are unavailable inside the devbox container. The
resulting ISO has BIOS and UEFI boot images and an updated EFI `grub.cfg`
containing `inst.ks=hd:LABEL=FEDORA-KWE-REMIX-45:/fedora-kwe-remix.ks`.

## Known limitations / next steps

- The installer and `/etc/os-release` still use Fedora 45 branding; only the
  remix marker, repo configs, wallpaper, greeter, packages, and helper identify
  the remix.
- `kernel-ogc*` updates are not delivered yet because the public remix update
  source is deferred. For now the kernel in the ISO is the current tested
  OGC build and all remix-managed packages are version-locked.
- Public releases need the signed GitHub Releases remix update source, a
  source-built (or policy-approved repackaged) `kernel-ogc*` pipeline, and a
  release upgrade plan.
- There is no automated snapshot/rollback integration.
- SELinux stays enforcing.
- Third-party packages (including KineticWE and LGL), Elegant GRUB2 Themes
  (GPL-3.0), the wallpaper, and the GRUB theme background generated from it
  retain their own licenses and redistribution terms.
