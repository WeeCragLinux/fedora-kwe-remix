# Fedora KWEEMIX

A minimal, reproducible **Fedora 45 KWEEMIX** built around:

- **KineticWE** (`theblackdon/kwee` COPR) as the Wayland desktop and greeter
- the **OGC kernel** packaged as the separate `kernel-ogc*` family, using
  Universal Blue's UEFI Secure Boot-signed OGC kernel build (the same signing
  key used by Bazzite)
- **Secure Boot and MOK enrollment support** for the OGC kernel through
  `kwe secureboot status` / `kwe secureboot enroll`, with the signed stock
  Fedora kernel kept as a fallback until the Universal Blue certificate is
  enrolled
- **KWE Welcome** (`weecrag-kwe-welcome`), the first-login helper with Tweaks,
  Repositories, Update, Updating Guide, KWE System Loadout install/open,
  First Browser, and Wallpapers sections in a live Noctalia-palette sidebar
- **KWE System Loadout** (`weecrag-system-loadout`), the WeeCrag fork of LGL
  System Loadout with KWE/Noctalia theming, an OBS Studio Flatpak tab and
  plugins, LGL-Luciole, and a cleaned-up catalog; installable on demand from
  the persistent local remix repository
- **git and fastfetch preinstalled**: git for wallpaper clones, fastfetch with
  the remix default config shown on interactive terminal launch (bash/fish)
- a clean custom **GRUB theme** adapted from the Modern Design Theme Set
  (vinceliuice, via the Gorgeous-GRUB Modern preview), with folded slate and
  warm rose ribbons, a centered boot menu, a rounded dark selection pill,
  minimal markers, and compact key hints

The remix intentionally ships **only the desktop environment and remix glue**.
Steam, Helium, Discord, ProtonPlus, Lutris, Heroic, MangoHud, OBS, browsers,
KWE System Loadout itself, and every other application are installed later by
the user.

> Status: personal test build with a GitHub-hosted signed update channel at
> `WeeCragLinux/fedora-kwe-remix`. There is no update daemon, timer, or
> performance/scheduler toggle. Remix-managed packages are version-locked;
> ordinary `dnf upgrade` updates Fedora, the stock kernel, and user apps, while
> user-triggered `remixctl update` verifies and applies signed GitHub Releases
> manifests. Releases are drafted by GitHub Actions and published manually.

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
  - `weecrag-system-loadout` (installable on demand from KWE Welcome, then
    version-locked)
  - `kernel-ogc*` packages, repackaged from the verified OGC Fedora 45 binary
    RPMs:
    - `kernel-ogc` (meta; installs core + modules)
    - `kernel-ogc-core`
    - `kernel-ogc-modules`
    - `kernel-ogc-devel` (optional; not installed by the ISO)
  - COPR packages:
    - `kineticwe`, `kineticwe-noctalia`, `xdg-desktop-portal-kwe`,
      `kineticwe-greeter` (installed and version-locked)
  - `minisign` (runtime verifier for signed remix updates)
  - `mokutil` (MOK enrollment and Secure Boot state)
- `fedora-kwe-remix-kernel` installs `remixctl`, the `kwe` short wrapper
  (`sudo kwe update` = `sudo remixctl update`), the boot-default guard, the
  minisign public key at `/usr/share/fedora-kwe-remix/remix-update.pub`, and
  the Universal Blue kernel-signing certificate at
  `/usr/share/fedora-kwe-remix/uefi-kernel-signing.der`.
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
- `kernel-ogc*` is a separate install-only family. A published OGC update can
  be installed alongside the previous OGC kernel and the stock kernel.
- `kernel-devel-matched` is not part of the OGC family at all. Fedora's own
  meta package may exist independently; it is never pulled back to OGC.
- Both kernels remain selectable in GRUB.
- The default is **OGC**. The ISO kickstart re-asserts the OGC default after
  Anaconda's bootloader stage, and the boot-time
  `fedora-kwe-remix-kernel-default.service` keeps the newest
  `/boot/vmlinuz-*-ogc*` entry as default on every boot.

`kernel-ogc*` is a **binary repackaging** of Universal Blue's signed Fedora 45
OGC artifact. The package payload and kernel-install scriptlets match the
upstream OGC packages, with the package family renamed, the RPM release given
a `.kweN` suffix, and `kernel-ogc-devel-matched` omitted.

### Secure Boot and EAC v2

The OGC `vmlinuz` is signed by **Universal Blue** with the same kernel-signing
key used by Bazzite. KWEEMIX does not generate or enroll its own Secure Boot
key. The Universal Blue certificate is shipped in
`fedora-kwe-remix-kernel` and users enroll that key as a MOK:

```bash
sudo kwe secureboot status
sudo kwe secureboot enroll
# reboot, then complete the MokManager screen
```

- With Secure Boot enabled and the Universal Blue MOK not yet enrolled, the
  boot guard keeps the Fedora-signed stock kernel as default so the machine
  remains bootable.
- With Secure Boot disabled, the OGC kernel remains the default as before.
  Enrollment is only required before turning Secure Boot on.
- On a fresh install with Secure Boot enabled, the kickstart queues the MOK
  enrollment request with the one-time MokManager password `kweemix`. At the
  first reboot choose **Enroll MOK**, enter `kweemix`, then continue. The
  stock kernel boots once, the boot guard switches the default to OGC, and the
  next reboot uses Secure Boot with the signed OGC kernel.
- Only the Universal Blue MOK should be enrolled for EAC v2. Additional
  unrecognized MOK keys can cause EAC v2 checks to fail.
- EAC v2 also depends on firmware/platform requirements such as TPM 2.0,
  measured boot, IOMMU, and kernel lockdown; use the LGL EAC v2 checker and a
  real game test before treating EAC v2 as supported.

## GRUB theme

`fedora-kwe-remix-grub-theme` installs a 2560x1440 GRUB theme adapted from the
[Modern Design Theme Set](https://github.com/vinceliuice/grub2-themes)
(vinceliuice, GPL-3.0), using the Modern preview in
[Jacksaur/Gorgeous-GRUB](https://github.com/Jacksaur/Gorgeous-GRUB) as the
visual reference:

- flat moonlit-slate background with folded slate, silver, and warm rose
  ribbons sampled from the remix wallpaper palette (the background artwork does
  not embed the wallpaper photo);
- centered boot menu over the clean right side, with a rounded dark slate
  selection pill, soft light-gray entries and bold warm-white selected text;
- minimal monochrome four-point markers instead of distro icons, a compact
  `FEDORA KWEEMIX` / `FEDORA 45 · GRUB BOOT MENU` brand overline, static
  key-hint keycaps, and a centered countdown label;
- lossless dithered `background.png` to avoid gradient banding;
- themed GRUB configuration via `/etc/default/grub` (`GRUB_THEME` and
  `GRUB_GFXMODE="2560x1440x32,1920x1080x32,1280x800x32,2560x1440,1920x1080,1280x800,auto"`);
- a BLS title helper (`/usr/libexec/fedora-kwe-remix/retitle-bls`) and
  kernel-install plugin (`/etc/kernel/install.d/99-fedora-kwe-remix-title.install`)
  that keep menu labels short, e.g. `Fedora KWEEMIX — OGC kernel 7.3.9`,
  `Fedora KWEEMIX — stock kernel 7.3.11`, and `Fedora KWEEMIX — rescue`;
- `/usr/libexec/fedora-kwe-remix/configure-grub-theme`, used by package
  scriptlets and the kickstart `%post`.

The theme is based on the Modern Design Theme Set (`vinceliuice/grub2-themes`)
and is distributed under GPL-3.0-only; Noto Sans is Apache-2.0. Attribution and
license texts are installed in `/usr/share/licenses/fedora-kwe-remix-grub-theme/`.

The layout is tuned for 2560x1440 (and 4K displays through the 2560x1440 mode
preference) and also fits full kernel labels and all four menu entries at
1920x1080.

The theme's static assets are checked in under
`packages/fedora-kwe-remix-grub-theme/theme/`; maintainers can regenerate them
inside devbox with:

```bash
distrobox enter devbox -- python3 scripts/build-grub-theme-assets.py
```

## KWE Welcome

`weecrag-kwe-welcome` is a GTK 4 app with a live Noctalia colour-scheme resolver,
bundled symbolic icons, a borderless window, and a compact settings sidebar. It
opens on a Welcome landing screen with seven sections:

- **Tweaks** — DNF `max_parallel_downloads` (1–20)
- **Repositories** — enable RPM Fusion Free, RPM Fusion Nonfree, and Terra
- **Update** — runs `kwe update` (`remixctl update` wrapper) through the
  privileged helper with a confirmation dialog and activity log
- **Updating Guide** — explains normal DNF updating, `kwe update` /
  `remixctl update`, version-locked remix packages, and the stock/OGC kernel split
- **System Loadout** — installs `weecrag-system-loadout` on demand from the
  local remix DNF repository (and version-locks it), or opens it when installed
- **First Browser** — 10 browser choices synced from LGL System Loadout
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

Boot the ISO in a UEFI VM or on the target machine with network access.
Secure Boot can stay enabled: the installer uses Fedora's signed shim/GRUB and
the stock Fedora installer kernel, and the installed OGC kernel is signed by
Universal Blue. Enroll the Universal Blue MOK certificate as described in
[Secure Boot and EAC v2](#secure-boot-and-eac-v2). Secure Boot is not supported
on legacy BIOS systems for the OGC kernel.

The kickstart contains **no storage, bootloader, language, timezone, network,
root-password, or user commands**. Anaconda stays interactive:

- the normal language and hub screens appear;
- **Installation Destination** reports "Kickstart insufficient" and opens the
  normal manual partitioning flow;
- **Root Account** and **User Creation** remain available;
- **Time & Date**, **Network & Host Name**, and **Software Selection** remain
  available.

The kickstart only runs a small `%post` after installation to retitle the BLS
boot entries, install the GRUB theme settings, regenerate `grub.cfg`, queue
Universal Blue MOK enrollment when Secure Boot is enabled, apply the
Secure Boot-aware default kernel choice, and apply remix version locks. It
does not partition disks or create users.

On a Secure Boot-enabled install, the first boot shows MokManager to enroll the
Universal Blue certificate (password `kweemix`). The stock Fedora kernel boots
until enrollment succeeds, then the boot guard makes the signed OGC kernel the
default. With Secure Boot off, OGC is the default immediately. KWE Welcome
opens once as a first-login popup, and KineticWE Greeter starts; there is no
first-boot OGC download.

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
sudo kwe update                # short form of: sudo remixctl update
sudo kwe status                # short form of: remixctl status
sudo kwe lock                  # short form of: sudo remixctl lock
# KWE Welcome's Update section calls the same 'kwe update' / 'remixctl update' command
```

`kwe` is a small wrapper installed by `fedora-kwe-remix-kernel` at
`/usr/bin/kwe`. It forwards every argument to `/usr/bin/remixctl`, so
`sudo kwe update` runs `sudo remixctl update`, `kwe status` runs
`remixctl status`, and so on. `remixctl` remains the full command name.

### Version-locked remix packages

These packages are pinned to the remix-tested versions by
`/etc/dnf/versionlock.toml`:

- `fedora-kwe-remix-release`, `fedora-kwe-remix-wallpapers`,
  `fedora-kwe-remix-desktop`, `fedora-kwe-remix-kernel`,
  `fedora-kwe-remix-grub-theme`
- `weecrag-kwe-welcome`, `weecrag-system-loadout` (when installed)
- `kineticwe`, `kineticwe-noctalia`, `kineticwe-greeter`,
  `xdg-desktop-portal-kwe`
- `kernel-ogc`, `kernel-ogc-core`, `kernel-ogc-modules`, and
  `kernel-ogc-devel` if installed

Normal `dnf upgrade` updates Fedora packages, dependencies, the **stock Fedora
kernel** (deliberately not locked), LGL/browsers/user apps, but skips the locked
remix packages. Only `remixctl update` can apply a newer remix package set
published by the remix maintainer. Upstream KineticWE COPR builds cannot move
locked KineticWE packages automatically; KineticWE updates are included only
when explicitly published in a signed remix manifest.

### Signed update channel

- Manifest URL:
  `https://github.com/WeeCragLinux/fedora-kwe-remix/releases/latest/download/remix-update.json`
  with `remix-update.json.minisig`
- Verification: minisign key ID `14756726A54512FD`; public key committed at
  `packaging/remix-update.pub` and installed at
  `/usr/share/fedora-kwe-remix/remix-update.pub`
- `remixctl update` runs normal DNF + Flatpak updates, then verifies and
  applies the latest published signed manifest. It validates the manifest
  schema/Fedora release/sequence, checks each selected RPM's size, SHA-256, and
  RPM metadata, temporarily unlocks only remix packages, installs atomically
  with DNF, re-locks the new versions, and records the applied sequence in
  `/var/lib/fedora-kwe-remix/applied-update.json`.
- If no manifest is published yet (HTTP 404), it reports that no published remix
  update is available and changes no locked packages. Signature or manifest
  failures fail closed and leave locks/packages unchanged.
- No update daemon exists; users run `sudo kwe update` (`sudo remixctl update`)
  or use KWE Welcome → Update. Draft GitHub Releases are not visible to
  `remixctl`; a maintainer must publish each draft release.
- `remixctl update` does **not** download the OGC kernel from an OCI artifact.
  OCI verification happens only in the build pipeline. There is no first-boot
  OGC service or OGC OCI fetch helper in the installed system.
- `remixctl kernel update` prints that `kernel-ogc` updates are delivered
  through signed remix updates.
- See `docs/updating.md` for details.

### Signed releases and CI

- Signed remix updates are published as GitHub Releases from this repository
  and applied only by user-triggered `remixctl update`.
- `.github/workflows/ci.yml` builds and tests the repository on pushes, pull
  requests, and manual dispatch; it does not publish releases.
- `.github/workflows/release.yml` is run manually, builds update assets, and
  creates a **draft** GitHub Release; the maintainer reviews the draft and
  publishes it manually.
- ISO files stay out of git. The ISO is built locally or, when explicitly
  requested, uploaded as a workflow artifact only.

## Build pipeline

The OGC pipeline is:

```text
scripts/fetch-ogc-rpms.py
  verify Universal Blue akmods cosign signature + image digest -> skopeo
  copy -> extract 4 kernel RPMs -> verify vmlinuz with UB kernel cert
scripts/build-ogc-rpms.sh
  extract the 4 UB-signed RPMs -> build unique kernel-ogc* RPMs at .kweN
scripts/build-rpms.sh
  build the remix RPMs (release, wallpapers, desktop, kernel, GRUB theme,
  weecrag-kwe-welcome, and weecrag-system-loadout)
scripts/build-iso.sh
  embed all RPMs in /kwe-remix-repo -> mkksiso -> rebuild EFI image -> ISO
scripts/validate.sh
  validate kickstart, RPM split, signatures, certificates, update helper, ISO
  contents, EFI, md5, and run the update-pipeline tests
scripts/write-manifest.sh
  record ISO + package + Universal Blue/OGC provenance in manifests/fedora-kwe-remix.lock
scripts/make-remix-update-manifest.py
  generate remix-update.json from release RPM assets (signed in CI)
scripts/release-needed.py / scripts/next-release-sequence.py
  manual upstream update checks and monotonic release sequence numbering
```

`fetch-ogc-rpms.py` uses the cosign binary in `build/cache/bin/cosign` (pinned
SHA-256), the pinned Universal Blue image-signing public key
(`packaging/ublue-akmods-cosign.pub`), and the pinned Universal Blue
kernel-signing certificate (`packaging/ublue-kernel-signing.der`) configured in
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
│   ├── fedora-kwe-remix-kernel/  # remixctl, kwe wrapper, locks, boot guard
│   ├── fedora-kwe-remix-grub-theme/  # Modern-based GRUB theme, assets, helpers
│   └── fedora-kwe-remix-ogc-kernel/
├── .github/workflows/       # ci.yml, release.yml (manual release workflow)
├── packaging/remix-update.pub  # minisign public key (key ID 14756726A54512FD)
├── packaging/ublue-kernel-signing.der  # Universal Blue kernel-signing certificate
├── packaging/ublue-akmods-cosign.pub  # Universal Blue akmods cosign public key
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
│   ├── write-manifest.sh
│   ├── make-remix-update-manifest.py
│   ├── release-needed.py
│   └── next-release-sequence.py
├── manifests/fedora-kwe-remix.lock
├── tests/
│   ├── vm-automated.ks      # TEST ONLY, never shipped in the ISO
│   ├── validate-kickstart.sh
│   ├── test_update_pipeline.py
│   └── test_release_helpers.py
└── docs/                    # updating.md
```

## Building inside devbox

Builds are **not** run on the host. The scripts refuse to run unless
`/run/.containerenv` and `/etc/fedora-kwe-remix-devbox` exist.

```bash
./build.sh setup      # one-time devbox tooling + COPR repos
./build.sh fetch      # Fedora Everything ISO + COPR RPMs + cosign/UB OGC RPMs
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
- Releases are drafted by the manual GitHub Actions Release workflow and
  require manual review/publication. Publish or delete pending drafts before
  running another release.
- There is no automated snapshot/rollback integration beyond restoring the
  previous versionlock file if a DNF transaction fails.
- The existing ISO built before the update pipeline lacks `remixctl` signed
  update support/the bundled public key; rebuild and reinstall from a new ISO
  before using the signed update channel on hardware.
- The ISO is not committed to git or attached to GitHub Releases; host it
  externally or download the `iso-artifact` workflow artifact (14-day retention).
- **Secure Boot depends on Universal Blue's signed OGC kernel build**: KWEEMIX
  does not sign kernels with its own key and only ships the Universal Blue
  certificate. If Universal Blue has not signed a new OGC kernel, KWEEMIX does
  not offer it as an EAC-compatible update. Secure Boot OGC booting requires
  UEFI and enrollment of the Universal Blue MOK.
- **EAC v2 is not yet validated end-to-end on KWEEMIX**: the Universal Blue
  signature and MOK key match Bazzite's trust model, but TPM 2.0, measured
  boot, IOMMU, lockdown, the LGL EAC v2 checker, and a real game test must be
  verified on target hardware. Additional unrecognized MOK keys can cause EAC
  v2 failures.
- Nvidia-specific prebuilt OGC modules and real-game verification remain
  deferred.
- SELinux stays enforcing.
- Third-party packages (including KineticWE and LGL), the Modern Design Theme
  Set / grub2-themes (GPL-3.0), and the wallpaper retain their own licenses
  and redistribution terms.
