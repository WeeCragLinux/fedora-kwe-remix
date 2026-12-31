# Updating Fedora KWEEMIX

There is **no update daemon, timer, scheduler toggle, or performance-profile
toggle**. Updating is user-triggered, like Fedora. Remix-managed packages are
version-locked and only move through `remixctl update` when a signed remix
update has been published to GitHub Releases.

## Normal updates vs remix updates

```bash
sudo dnf upgrade --refresh     # Fedora, stock kernel, LGL, browsers, user RPM apps
flatpak update                 # user-installed Flatpak apps
sudo kwe update                # normal DNF + Flatpak updates, then signed remix updates
sudo kwe status                # kernels, packages, locks, update source/key/state
sudo kwe lock                  # reapply locks for installed remix packages
sudo kwe secureboot status     # Secure Boot and Universal Blue MOK state
sudo kwe secureboot enroll     # queue Universal Blue kernel key enrollment
```

`kwe` is the short wrapper installed by `fedora-kwe-remix-kernel`; it forwards
all arguments to `/usr/bin/remixctl`, so `sudo kwe update` is equivalent to
`sudo remixctl update` and `kwe status` is equivalent to `remixctl status`.

- **Normal `dnf upgrade`** updates Fedora packages, dependencies, the stock
  Fedora fallback kernel, and user-installed apps such as LGL System Loadout,
  browsers, and Steam. It **skips** version-locked remix packages.
- **`kwe update` / `remixctl update`** does everything normal DNF does for
  updating, updates Flatpak apps when Flatpak is installed, then fetches and
  applies the latest published signed remix update if it is newer than what
  the system has applied.
- **KWE Welcome → Update** calls the same `kwe update` / `remixctl update`
  command with a confirmation dialog and activity log.

## Version-locked remix packages

The kickstart `%post` runs `remixctl lock`, which writes exact EVR entries for
all installed remix-managed packages into `/etc/dnf/versionlock.toml` using
DNF5's versionlock plugin (`dnf5-plugins`). `remixctl update` reapplies the
locks before running the normal DNF upgrade, temporarily relaxes only remix
locks while installing a verified update, and then reapplies them for the new
versions.

Locked packages:

- Fedora KWEEMIX glue: `fedora-kwe-remix-release`,
  `fedora-kwe-remix-wallpapers`, `fedora-kwe-remix-desktop`,
  `fedora-kwe-remix-kernel`, `fedora-kwe-remix-grub-theme`
- First-party apps: `weecrag-kwe-welcome`, `weecrag-system-loadout` (when
  installed)
- KineticWE: `kineticwe`, `kineticwe-noctalia`, `kineticwe-greeter`,
  `xdg-desktop-portal-kwe`
- OGC kernel: `kernel-ogc`, `kernel-ogc-core`, `kernel-ogc-modules`, and
  `kernel-ogc-devel` if installed

**Not locked:**

- Stock Fedora `kernel*` packages update normally through both DNF and
  `remixctl update`.
- LGL System Loadout and other user-installed applications are not
  version-locked. KWE System Loadout is installed on demand from KWE Welcome →
  **System Loadout**; once installed it updates through signed remix updates.
- KWE Welcome's browser picks are user apps and update normally through DNF or
  Flatpak.

`remixctl lock` preserves any non-remix versionlock entries already present in
`/etc/dnf/versionlock.toml` and replaces only remix-managed entries. The lock
file is written atomically and only rewritten when it changes.

## Signed remix updates

Remix updates are published as GitHub Releases in
`WeeCragLinux/fedora-kwe-remix`. `remixctl update` uses:

- Manifest URL:
  `https://github.com/WeeCragLinux/fedora-kwe-remix/releases/latest/download/remix-update.json`
- Signature asset: `remix-update.json.minisig` (minisign)
- Public key: `/usr/share/fedora-kwe-remix/remix-update.pub` (key ID
  `14756726A54512FD`), shipped by `fedora-kwe-remix-kernel`
- Runtime verifier dependency: `minisign` (installed by the ISO/kickstart and
  required by `fedora-kwe-remix-kernel`)
- Applied state: `/var/lib/fedora-kwe-remix/applied-update.json`

Update behavior:

1. Run normal DNF and Flatpak updates first.
2. Fetch `remix-update.json` and `remix-update.json.minisig` from the latest
   published release. Draft releases are ignored by GitHub's `latest` URL.
   If no manifest has been published yet (HTTP 404), `remixctl update` reports
   that no published remix update is available yet and changes no locked
   packages.
3. Verify the minisign signature against the installed public key. Verification
   failure, a missing signature, malformed JSON, an unsupported schema, wrong
   Fedora release, or an invalid/non-increasing sequence number fails closed
   and leaves packages unchanged.
4. Read package names, EVRs, architectures, filenames, sizes, and SHA-256
   hashes from the signed manifest. Only packages already installed on the
   system are considered; a manifest package is selected only when its EVR is
   newer than the newest installed version.
5. Download each selected RPM from the same GitHub Release and verify its size,
   SHA-256, and RPM `NAME`/`EVR`/`ARCH` metadata.
6. Preserve non-remix versionlock entries, temporarily remove remix locks,
   install the verified RPMs with DNF, reapply remix locks for the installed
   versions, and record the applied sequence and release tag. If DNF fails, the
   previous versionlock file is restored.
7. Recommend a reboot if `kernel-ogc*`, KineticWE packages, or the remix kernel
   helper package changed.

`sudo kwe status` (or `sudo remixctl status`) reports the running/default
kernel, installed kernel families, locked remix packages, the update source
URL, whether the bundled public key is present, and the applied update
sequence/tag.

## What remix updates can contain

The signed manifest generated by the release workflow covers:

- first-party remix packages: `fedora-kwe-remix-*`,
  `weecrag-kwe-welcome`, `weecrag-system-loadout`
- `kernel-ogc`, `kernel-ogc-core`, `kernel-ogc-modules`, `kernel-ogc-devel`
- KineticWE packages only when explicitly included in a published release

Upstream KineticWE COPR builds and normal DNF upgrades cannot move locked
KineticWE packages automatically. A KineticWE update reaches users only after
a signed draft release including KineticWE is reviewed and published.

OGC kernel updates are built from Universal Blue's verified signed OGC
artifacts and published as draft GitHub Releases for maintainer review. A
maintainer must manually publish the draft before users receive it.

## Secure Boot and the Universal Blue kernel key

`kernel-ogc` is repackaged from Universal Blue's signed OGC kernel build. The
kernel-signing certificate is installed by `fedora-kwe-remix-kernel` at:

```text
/usr/share/fedora-kwe-remix/uefi-kernel-signing.der
```

The certificate is Universal Blue's kernel-signing key (the same key used by
Bazzite), not a KWEEMIX-generated key. KWEEMIX does not possess the matching
private key and cannot sign OGC kernels itself.

- `sudo kwe secureboot status` shows firmware Secure Boot state, whether the
  certificate is installed, and whether the MOK is enrolled.
- `sudo kwe secureboot enroll` queues the certificate with `mokutil`. You set a
  one-time password, reboot, and complete the MokManager screen.
- If Secure Boot is enabled and the certificate is not enrolled, the boot guard
  keeps the newest Fedora-signed stock kernel as the GRUB default. Once the
  certificate is enrolled, the guard selects the newest OGC kernel again.
- `sudo kwe update` delivers the signed OGC kernel and the certificate package,
  but does not silently enroll the key or change firmware settings.
- Do not enroll additional unrecognized MOK keys for EAC v2. EAC v2 checks all
  enrolled MOKs, and extra custom keys can cause it to fail even when booting
  the signed OGC kernel. Enroll Universal Blue's certificate only.
- EAC v2 additionally depends on firmware/platform features such as TPM 2.0,
  measured boot, IOMMU, and kernel lockdown. Validate with the LGL EAC v2
  checker and a real game before treating EAC v2 as supported.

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
- A signed remix update can install a newer `kernel-ogc*` set alongside the
  previously installed OGC kernel; old kernels remain selectable in GRUB.
- DNF never turns `kernel-devel-matched` or another stock package into a
  downgrade loop against OGC.
- Stock kernel updates install alongside `kernel-ogc*`; they do not remove or
  replace OGC. New stock kernel BLS entries get the short remix menu label via
  the kernel-install plugin.
- The boot helper in `fedora-kwe-remix-kernel` selects the newest installed
  `/boot/vmlinuz-*-ogc*` as the default GRUB entry after every boot.
- `kernel-ogc-devel-matched` is deliberately not shipped. If you need build
  files for out-of-tree modules, install `kernel-ogc-devel` explicitly; the
  next `remixctl lock`/`remixctl update` includes it in the remix lock.

## GRUB theme after kernel updates

`fedora-kwe-remix-grub-theme` ships a kernel-install plugin
(`99-fedora-kwe-remix-title.install`) that rewrites each new BLS entry title
after Fedora's own kernel-install runs:

```text
Fedora KWEEMIX — OGC kernel 7.3.9
Fedora KWEEMIX — stock kernel 7.3.11
Fedora KWEEMIX — rescue
```

The short labels keep the themed GRUB menu readable for both kernel families.
They are display labels only: the `linux`, `initrd`, and `options` lines in the
BLS entry are untouched. Newly installed stock and OGC kernels stay selectable,
while the OGC default guard keeps selecting the newest `/boot/vmlinuz-*-ogc*`
entry.

## What about `remixctl kernel update`?

```bash
sudo kwe kernel update
# same as: sudo remixctl kernel update
```

prints an informational message explaining that `kernel-ogc` updates are
delivered through signed remix updates via `sudo kwe update` (or
`sudo remixctl update`). The Universal Blue-signed OCI artifact is only used by
the **build pipeline** (`scripts/fetch-ogc-rpms.py`) to download, verify, and
repackage OGC kernels.

## LGL, browsers, and Flatpak apps

- LGL System Loadout is not preinstalled; install it from KWE Welcome's
  **System Loadout** section (which installs KWE System Loadout from the local
  remix repo). Once installed it updates through signed remix updates.
- Browsers chosen in KWE Welcome's **First Browser** section are normal Fedora,
  vendor-repo, COPR, or Flatpak packages and update through their source.
- KineticWE is installed from the ISO and version-locked as part of the remix.
- OBS plugins and other Flatpaks installed through KWE System Loadout update
  through Flathub with `flatpak update` (or `remixctl update`).

## Troubleshooting

- **Signature verification failed**: confirm the release manifest and
  `.minisig` were published together and signed with the key matching
  `packaging/remix-update.pub` / `/usr/share/fedora-kwe-remix/remix-update.pub`.
  An older ISO that predates the public key/update support cannot verify signed
  updates; reinstall from a new ISO.
- **No published remix update is available yet**: no release with
  `remix-update.json` is published yet (or the latest published release lacks
  the manifest). The maintainer needs to publish a release containing the
  manifest.
- **Source is up to date (sequence N)**: the system already applied that
  sequence. Sequences only increase; older manifests are ignored.
- **System has older ISO packages than the published release**: `remixctl
  update` installs every installed remix package for which the manifest has a
  newer EVR and records the release sequence.

## Fedora 46 and later

Cross-release upgrades are a separate release engineering task: publish a
Fedora 46 remix release with a manifest targeting Fedora 46, rebuild
`kernel-ogc*` and remix packages for Fedora 46, publish a new ISO containing an
updated `remixctl`/Fedora target and public key if needed, and verify
KineticWE/LGL support, the boot helper, and the signed update chain before
offering users an upgrade.
