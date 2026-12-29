# Updating Fedora KWE Remix

There is **no update daemon, timer, scheduler toggle, or performance-profile
toggle**. Updating is user-triggered, like Fedora. Remix-managed packages are
version-locked and only move through `remixctl update` when a remix update is
published by the maintainer.

## Normal updates vs remix updates

```bash
sudo dnf upgrade --refresh     # Fedora, stock kernel, LGL, browsers, user RPM apps
flatpak update                 # user-installed Flatpak apps
sudo remixctl update           # normal DNF + Flatpak updates, then published remix updates
sudo remixctl status           # kernels, packages, version-locked remix packages
sudo remixctl lock             # reapply locks for installed remix packages
```

- **Normal `dnf upgrade`** updates Fedora packages, dependencies, the stock
  Fedora fallback kernel, and user-installed apps such as LGL System Loadout,
  browsers, and Steam. It **skips** version-locked remix packages.
- **`remixctl update`** does everything normal DNF does for updating, updates
  Flatpak apps when Flatpak is installed, and then applies a remix update on
  top if the remix maintainer has published one.
- **KWE Welcome → Update** calls the same `remixctl update` command with a
  confirmation and activity log.
- The signed GitHub Releases remix update source is **not configured yet** in
  this test build. Until it is, `remixctl update` leaves locked remix packages
  at the versions shipped in the ISO while normal Fedora, stock kernel, and app
  updates continue.

## Version-locked remix packages

The kickstart `%post` runs `remixctl lock`, which writes exact EVR entries for
all installed remix-managed packages into `/etc/dnf/versionlock.toml` using
DNF5's versionlock plugin (`dnf5-plugins`). `remixctl update` reapplies the
locks before running the normal DNF upgrade.

Locked packages:

- Fedora KWE Remix glue: `fedora-kwe-remix-release`,
  `fedora-kwe-remix-wallpapers`, `fedora-kwe-remix-desktop`,
  `fedora-kwe-remix-kernel`, `fedora-kwe-remix-grub-theme`,
  `weecrag-kwe-welcome`
- KineticWE: `kineticwe`, `kineticwe-noctalia`, `kineticwe-greeter`,
  `xdg-desktop-portal-kwe`
- OGC kernel: `kernel-ogc`, `kernel-ogc-core`, `kernel-ogc-modules`, and
  `kernel-ogc-devel` if installed

**Not locked:**
- Stock Fedora `kernel*` packages update normally through both DNF and
  `remixctl update`.
- LGL System Loadout and other user-installed applications are not
  version-locked; install LGL from KWE Welcome's **LGL Loadout** tab on demand.
  Once installed, LGL updates through DNF and through `remixctl update`.
- KWE Welcome's browser picks are user apps and update normally through DNF or
  Flatpak.

`remixctl lock` preserves any non-remix versionlock entries already present in
`/etc/dnf/versionlock.toml` and replaces only remix-managed entries. The lock
file is written atomically and only rewritten when it changes.

## How remix updates will work when published

Only a newer remix update published by the maintainer can move the locked
packages, and only when `remixctl update` runs. Upstream KineticWE COPR builds
do not move them automatically.

The planned update transport is GitHub Releases with a signed update manifest
listing exact package NEVRAs, asset names, and SHA-256 hashes. `remixctl update`
will verify the manifest signature and hashes, temporarily unlock only the
pinned remix packages, install the verified RPMs, refresh the version locks,
and record the applied remix release. Until that source and signing key are
configured, this test build reports that no remix update source is configured
and changes no locked remix packages.

## Kernel family split

The OGC kernel is packaged as its own install-only family:

```text
kernel-ogc
kernel-ogc-core
kernel-ogc-modules
kernel-ogc-devel      (optional; not installed by the ISO)
```

Fedora's stock kernel stays on the normal kernel package names:

```text
kernel
kernel-core
kernel-modules
...
```

Because the package names are different:

- `dnf upgrade` updates stock Fedora `kernel*` packages only; it does not move
  `kernel-ogc*` (which is also version-locked).
- DNF never turns `kernel-devel-matched` or another stock package into a
  downgrade loop against OGC.
- Stock kernel updates install alongside `kernel-ogc*`; they do not remove or
  replace OGC. New stock kernel BLS entries get the short remix menu label via
  the kernel-install plugin.
- The boot helper in `fedora-kwe-remix-kernel` selects the newest installed
  `/boot/vmlinuz-*-ogc*` as the default GRUB entry after every boot.
- `kernel-ogc-devel-matched` is deliberately not shipped. If you need build
  files for out-of-tree modules, install `kernel-ogc-devel` explicitly; the
  next `remixctl lock`/`remixctl update` will include it in the remix lock.

## GRUB theme after kernel updates

`fedora-kwe-remix-grub-theme` ships a kernel-install plugin
(`99-fedora-kwe-remix-title.install`) that rewrites each new BLS entry title
after Fedora's own kernel-install runs:

```text
Fedora KWE Remix — OGC kernel 7.3.9
Fedora KWE Remix — stock kernel 7.3.11
Fedora KWE Remix — rescue
```

The short labels keep the themed GRUB menu readable for both kernel families.
They are display labels only: the `linux`, `initrd`, and `options` lines in the
BLS entry are untouched. Newly installed stock kernels stay selectable, while
the OGC default guard keeps selecting the newest `/boot/vmlinuz-*-ogc*` entry.

## What about `remixctl kernel update`?

The public Fedora KWE Remix update source is not published yet. In this test
ISO:

```bash
sudo remixctl kernel update
```

prints an informational message and makes no changes. OGC kernel and remix
package updates will be delivered through `remixctl update` when the signed
remix update source is published.

The OCI artifact is only used by the **build pipeline**
(`scripts/fetch-ogc-rpms.py`) to download, verify, and repackage OGC kernels.

## LGL, browsers, and Flatpak apps

- LGL System Loadout is not preinstalled; install it from KWE Welcome's
  **LGL Loadout** tab. Once installed it updates normally through DNF.
- Browsers chosen in KWE Welcome's **First Browser** tab are normal Fedora,
  vendor-repo, COPR, or Flatpak packages and update through their source.
- KineticWE is installed from the ISO and version-locked as part of the remix.
- ProtonPlus, Discord, and other Flatpaks installed through LGL or the browser
  tab update through Flathub with `flatpak update` (or `remixctl update`).
- LGL is install-only and does not manage updates.
- LGL's CachyOS kernel and scheduler cards are unsupported.

## Fedora 46 and later

Cross-release upgrades are a separate release engineering task: publish a
Fedora 46 remix repo/release source, rebuild `kernel-ogc*` and remix packages
for Fedora 46, verify KineticWE/LGL support, and test the boot helper and image
before offering users an upgrade.
