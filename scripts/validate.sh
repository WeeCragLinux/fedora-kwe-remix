#!/bin/bash
# Validate the repository, kickstart, RPMs, and ISO. Runs inside devbox.
set -euo pipefail

if [ ! -e /run/.containerenv ] || [ ! -e /etc/fedora-kwe-remix-devbox ]; then
    echo "ERROR: validate.sh must run inside the devbox distrobox." >&2
    exit 1
fi

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ISO="$ROOT/out/iso/fedora-kwe-remix-45-x86_64.iso"
KS="$ROOT/kickstart/fedora-kwe-remix.ks"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

fail() { echo "FAIL: $*" >&2; exit 1; }
ok() { echo "ok: $*"; }

[ -f "$ISO" ] || fail "missing ISO: $ISO"
[ -f "$ISO.sha256" ] || fail "missing ISO checksum file"
( cd "$(dirname "$ISO")" && sha256sum -c "$(basename "$ISO.sha256")" ) || fail "ISO checksum"
ok "ISO checksum"

# Kickstart syntax and interactive-install invariants.
ksvalidator "$KS" || fail "ksvalidator rejected kickstart"
ok "ksvalidator"
if grep -Eq '^[[:space:]]*(part|partition|autopart|clearpart|ignoredisk|bootloader|user|rootpw|network|lang|keyboard|timezone|services|xconfig|text|reboot|poweroff|halt)[[:space:]]' "$KS"; then
    fail "kickstart contains a command that would bypass interactive Everything spokes"
fi
grep -q '^repo --name=fedora-kwe-remix --baseurl=file:///run/install/repo/kwe-remix-repo/$' "$KS" \
    || fail "remix local repo line missing"
grep -q '^%packages$' "$KS" || fail "package section missing"
grep -q '^fedora-kwe-remix-grub-theme$' "$KS" || fail "GRUB theme package missing from kickstart"
grep -q '^weecrag-kwe-welcome$' "$KS" || fail "KWE Welcome package missing from kickstart"
grep -q '^git$' "$KS" || fail "git package missing from kickstart"
grep -q '^git$' "$ROOT/tests/vm-automated.ks" || fail "git package missing from test kickstart"
grep -q '^fastfetch$' "$KS" || fail "fastfetch package missing from kickstart"
grep -q '^fastfetch$' "$ROOT/tests/vm-automated.ks" || fail "fastfetch package missing from test kickstart"
grep -q '^minisign$' "$KS" || fail "minisign package missing from kickstart"
grep -q '^minisign$' "$ROOT/tests/vm-automated.ks" || fail "minisign package missing from test kickstart"
grep -q '^mokutil$' "$KS" || fail "mokutil package missing from kickstart"
grep -q '^mokutil$' "$ROOT/tests/vm-automated.ks" || fail "mokutil package missing from test kickstart"
grep -q 'secureboot enroll --password kweemix' "$KS" || fail "kickstart does not queue kernel MOK enrollment"
grep -q 'ensure-ogc-default' "$KS" || fail "kickstart does not use the Secure Boot-aware boot guard"
if grep -q '^weecrag-system-loadout$' "$KS"; then
    fail "weecrag-system-loadout must remain an installable choice, not preinstalled"
fi
if grep -q '^lgl-system-loadout$' "$KS"; then
    fail "lgl-system-loadout must not be preinstalled by the kickstart"
fi
grep -q '/usr/bin/remixctl lock' "$KS" || fail "kickstart does not apply remix version locks"
grep -q 'retitle-bls' "$KS" || fail "kickstart does not retitle BLS entries"
grep -q 'configure-grub-theme install' "$KS" || fail "kickstart does not configure GRUB theme"
grep -q 'grub2-mkconfig -o /boot/grub2/grub.cfg' "$KS" || fail "kickstart does not regenerate GRUB config"
ok "kickstart keeps storage/user/etc. spokes interactive"

# Built RPMs.
for prefix in \
    fedora-kwe-remix-release \
    fedora-kwe-remix-wallpapers \
    fedora-kwe-remix-desktop \
    fedora-kwe-remix-kernel \
    fedora-kwe-remix-grub-theme; do
    ls "$ROOT"/build/rpmbuild/RPMS/noarch/"$prefix"-*.rpm >/dev/null 2>&1 \
        || fail "missing built RPM: $prefix"
done
for prefix in kernel-ogc kernel-ogc-core kernel-ogc-modules kernel-ogc-devel; do
    ls "$ROOT"/build/rpmbuild/RPMS/x86_64/"$prefix"-[0-9]*.rpm >/dev/null 2>&1 \
        || fail "missing built RPM: $prefix"
done
ls "$ROOT"/build/rpmbuild/RPMS/x86_64/weecrag-kwe-welcome-[0-9]*.rpm >/dev/null 2>&1 \
    || fail "missing built RPM: weecrag-kwe-welcome"
ok "all remix and kernel-ogc RPMs built"

# RPM sanity: required files, parser/dependency invariants, and kernel-ogc split.
python3 - "$ROOT" <<'PY'
import glob, os, pathlib, re, subprocess, sys, tempfile
root = sys.argv[1]
def one(pattern, subdir="noarch"):
    paths = glob.glob(os.path.join(root, "build/rpmbuild/RPMS", subdir, pattern))
    assert len(paths) == 1, (pattern, paths)
    return paths[0]
def rpm_files(path):
    return subprocess.check_output(["rpm", "-qlp", path], text=True).splitlines()
def rpm_requires(path):
    return subprocess.check_output(["rpm", "-qp", "--requires", path], text=True).splitlines()
def rpm_provides(path):
    return subprocess.check_output(["rpm", "-qp", "--provides", path], text=True).splitlines()
def rpm_name(path):
    return subprocess.check_output(["rpm", "-qp", "--qf", "%{NAME}", path], text=True).strip()
def rpm_scripts(path):
    return subprocess.check_output(["rpm", "-qp", "--scripts", path], text=True)

remix_kernel = one("fedora-kwe-remix-kernel-*.rpm")
theme = one("fedora-kwe-remix-grub-theme-*.rpm")

tf = rpm_files(theme)
for name in [
    "/boot/grub2/themes/fedora-kwe-remix/theme.txt",
    "/boot/grub2/themes/fedora-kwe-remix/background.png",
    "/boot/grub2/themes/fedora-kwe-remix/select_w.png",
    "/boot/grub2/themes/fedora-kwe-remix/select_c.png",
    "/boot/grub2/themes/fedora-kwe-remix/select_e.png",
    "/boot/grub2/themes/fedora-kwe-remix/NotoSans-Regular-26.pf2",
    "/boot/grub2/themes/fedora-kwe-remix/NotoSans-Bold-28.pf2",
    "/boot/grub2/themes/fedora-kwe-remix/NotoSans-Regular-24.pf2",
    "/boot/grub2/themes/fedora-kwe-remix/icons/unknown.png",
    "/boot/grub2/themes/fedora-kwe-remix/icons/efi.png",
    "/usr/libexec/fedora-kwe-remix/retitle-bls",
    "/usr/libexec/fedora-kwe-remix/configure-grub-theme",
    "/etc/kernel/install.d/99-fedora-kwe-remix-title.install",
    "/usr/share/licenses/fedora-kwe-remix-grub-theme/NOTICE",
    "/usr/share/licenses/fedora-kwe-remix-grub-theme/grub2-themes-GPL-3.0.txt",
]:
    assert name in tf, (name, tf)
assert "GPL-3.0-only" in subprocess.check_output(["rpm", "-qp", "--qf", "%{LICENSE}", theme], text=True)
assert any("GRUB_THEME" in f for f in subprocess.check_output(
    ["bash", "-c", f"rpm2cpio {theme} | cpio -i --to-stdout ./usr/libexec/fedora-kwe-remix/configure-grub-theme 2>/dev/null"],
    text=True).splitlines())
theme_scripts = subprocess.check_output(["rpm", "-qp", "--scripts", theme], text=True)
assert "configure-grub-theme install" in theme_scripts, theme_scripts

release = one("fedora-kwe-remix-release-*.rpm")
wallpapers = one("fedora-kwe-remix-wallpapers-*.rpm")
desktop = one("fedora-kwe-remix-desktop-*.rpm")
remix_kernel = one("fedora-kwe-remix-kernel-*.rpm")

rf = rpm_files(release)
for name in [
    "/etc/yum.repos.d/fedora-kwe-remix-local.repo",
    "/usr/share/fedora-kwe-remix/repo/repodata/repomd.xml",
    "/etc/fedora-kwe-remix-release",
    "/etc/yum.repos.d/fedora-kwe-remix-copr.repo",
    "/etc/pki/rpm-gpg/RPM-GPG-KEY-theblackdon-kwee",
    "/etc/pki/rpm-gpg/RPM-GPG-KEY-linuxgamerlife-lgl-toolkit",
    "/etc/pki/rpm-gpg/RPM-GPG-KEY-punktfunk",
    "/etc/pki/rpm-gpg/RPM-GPG-KEY-punktfunk-repository",
]:
    assert name in rf, (name, rf)
release_scripts = rpm_scripts(release)
for key in [
    "/etc/pki/rpm-gpg/RPM-GPG-KEY-punktfunk",
    "/etc/pki/rpm-gpg/RPM-GPG-KEY-punktfunk-repository",
]:
    assert f"rpm --import {key}" in release_scripts, release_scripts

wf = rpm_files(wallpapers)
assert "/usr/share/wallpapers/fedora-kwe-remix/default.png" in wf, wf
assert "/etc/skel/.config/noctalia-kwe/90-fedora-kwe-remix.toml" in wf, wf

df = rpm_files(desktop)
assert "/usr/libexec/fedora-kwe-remix/greeter-setup" in df, df
for fastfetch_path in [
    "/etc/skel/.config/fastfetch/config.jsonc",
    "/etc/skel/.bashrc.d/90-fastfetch.sh",
    "/etc/skel/.config/fish/functions/fish_greeting.fish",
]:
    assert fastfetch_path in df, (fastfetch_path, df)
desktop_req = rpm_requires(desktop)
assert "lgl-system-loadout" not in desktop_req, desktop_req
assert not any(r.startswith("lgl-system-loadout") for r in desktop_req), desktop_req

welcome = one("weecrag-kwe-welcome-[0-9]*.rpm", "x86_64")
wf_welcome = rpm_files(welcome)
for name in [
    "/usr/bin/weecrag-kwe-welcome",
    "/usr/libexec/weecrag-kwe-welcome/weecrag-kwe-welcome-helper",
    "/usr/share/applications/com.weecrag.kwe-welcome.desktop",
    "/usr/share/metainfo/com.weecrag.kwe-welcome.metainfo.xml",
    "/etc/skel/.config/autostart/com.weecrag.kwe-welcome.desktop",
]:
    assert name in wf_welcome, (name, wf_welcome)

welcome_req = rpm_requires(welcome)
assert "git" in welcome_req, welcome_req
assert any(f.startswith("/usr/share/fedora-kwe-remix/repo/weecrag-system-loadout-") and f.endswith(".rpm") for f in rf), rf
for name in ["/usr/share/icons/hicolor/48x48/apps/weecrag-kwe-welcome.png",
             "/usr/share/icons/hicolor/64x64/apps/weecrag-kwe-welcome.png",
             "/usr/share/icons/hicolor/128x128/apps/weecrag-kwe-welcome.png",
             "/usr/share/icons/hicolor/256x256/apps/weecrag-kwe-welcome.png"]:
    assert name in wf_welcome, (name, wf_welcome)

kf = rpm_files(remix_kernel)
for name in [
    "/usr/bin/remixctl",
    "/usr/bin/kwe",
    "/usr/libexec/fedora-kwe-remix/ensure-ogc-default",
    "/usr/lib/systemd/system/fedora-kwe-remix-kernel-default.service",
    "/usr/lib/systemd/system/multi-user.target.wants/fedora-kwe-remix-kernel-default.service",
    "/usr/share/fedora-kwe-remix/remix-update.pub",
    "/usr/share/fedora-kwe-remix/uefi-kernel-signing.der",
]:
    assert name in kf, (name, kf)
embedded_pub = subprocess.check_output(
    ["bash", "-c", f"rpm2cpio {remix_kernel} | cpio -i --to-stdout ./usr/share/fedora-kwe-remix/remix-update.pub 2>/dev/null"]
)
assert embedded_pub == (pathlib.Path(root) / "packaging/remix-update.pub").read_bytes(), embedded_pub
assert b"14756726A54512FD" in embedded_pub, embedded_pub
embedded_uefi_cert = subprocess.check_output(
    ["bash", "-c", f"rpm2cpio {remix_kernel} | cpio -i --to-stdout ./usr/share/fedora-kwe-remix/uefi-kernel-signing.der 2>/dev/null"]
)
assert embedded_uefi_cert == (pathlib.Path(root) / "packaging/ublue-kernel-signing.der").read_bytes()
assert "4e5c68474cb133fd8984d9599762cece9100c3e6cd8a9709aeaabd85dd9e70d1" in subprocess.check_output(
    ["sha256sum", str(pathlib.Path(root) / "packaging/ublue-kernel-signing.der")], text=True
)
for forbidden in [
    "/etc/fedora-kwe-remix/kernel.json",
    "/usr/lib/systemd/system/fedora-kwe-remix-firstboot.service",
]:
    assert forbidden not in kf, (forbidden, kf)

req = rpm_requires(remix_kernel)
for name in ["python3", "dnf5", "dnf5-plugins", "grubby", "kernel-ogc", "minisign", "mokutil"]:
    assert name in req, (name, req)
for forbidden in ["skopeo", "curl"]:
    assert forbidden not in req, (forbidden, req)
remixctl_src = subprocess.check_output(
    ["bash", "-c", f"rpm2cpio {remix_kernel} | cpio -i --to-stdout ./usr/bin/remixctl 2>/dev/null"],
    text=True)
kwe_src = subprocess.check_output(
    ["bash", "-c", f"rpm2cpio {remix_kernel} | cpio -i --to-stdout ./usr/bin/kwe 2>/dev/null"],
    text=True)
assert 'exec /usr/bin/remixctl "$@"' in kwe_src, kwe_src
for required in [
    "versionlock.toml", "weecrag-kwe-welcome", "kernel-ogc", "kineticwe",
    "remix-update.pub", "releases/latest/download/remix-update.json",
    "applied-update.json", "perform_remix_update", "minisign",
    "uefi-kernel-signing.der", "secureboot", "queue_kernel_cert_enrollment",
]:
    assert required in remixctl_src, required

ogc_meta = one("kernel-ogc-[0-9]*.rpm", "x86_64")
ogc_core = one("kernel-ogc-core-[0-9]*.rpm", "x86_64")
ogc_modules = one("kernel-ogc-modules-[0-9]*.rpm", "x86_64")
ogc_devel = one("kernel-ogc-devel-[0-9]*.rpm", "x86_64")

# Package names are a completely separate family; the old collision-prone
# names must not be produced.
assert rpm_name(ogc_meta) == "kernel-ogc"
assert rpm_name(ogc_core) == "kernel-ogc-core"
assert rpm_name(ogc_modules) == "kernel-ogc-modules"
assert rpm_name(ogc_devel) == "kernel-ogc-devel"
for package in (ogc_meta, ogc_core, ogc_modules, ogc_devel):
    evr = subprocess.check_output(["rpm", "-qp", "--qf", "%{EVR}", package], text=True)
    assert evr == "7.3.9-ogc2.1.fc45.kwe1", (package, evr)
for package, name in (
    (ogc_meta, "kernel-ogc"),
    (ogc_core, "kernel-ogc-core"),
    (ogc_modules, "kernel-ogc-modules"),
    (ogc_devel, "kernel-ogc-devel"),
):
    obsoletes = subprocess.check_output(["rpm", "-qp", "--obsoletes", package], text=True)
    assert f"{name} = 7.3.9-ogc2.1.fc45" in obsoletes, (package, obsoletes)

core_provides = rpm_provides(ogc_core)
modules_provides = rpm_provides(ogc_modules)
devel_provides = rpm_provides(ogc_devel)
assert "installonlypkg(kernel)" in core_provides, core_provides
assert "installonlypkg(kernel-module)" in modules_provides, modules_provides
assert "installonlypkg(kernel)" in devel_provides, devel_provides
assert any(p.startswith("kernel-ogc-core-uname-r = 7.3.9-ogc2.1.fc45.x86_64") for p in core_provides), core_provides

meta_requires = rpm_requires(ogc_meta)
assert any(r.startswith("kernel-ogc-core = ") for r in meta_requires), meta_requires
assert any(r.startswith("kernel-ogc-modules = ") for r in meta_requires), meta_requires

kver = "7.3.9-ogc2.1.fc45.x86_64"
core_files = rpm_files(ogc_core)
module_files = rpm_files(ogc_modules)
assert f"/lib/modules/{kver}/vmlinuz" in core_files, core_files
assert f"/lib/modules/{kver}/.vmlinuz.hmac" in core_files, core_files
assert f"/lib/modules/{kver}/kernel" in module_files, module_files
assert not any(f.endswith("/vmlinuz") or f.endswith("/config") for f in module_files), module_files
assert any(f.startswith(f"/usr/src/kernels/{kver}") for f in rpm_files(ogc_devel))
assert any(f == f"/lib/modules/{kver}/build" for f in rpm_files(ogc_devel))

# The packaged OGC kernel image must carry Universal Blue's Secure Boot signature.
with tempfile.TemporaryDirectory(prefix="kwe-sbverify-") as sbtmp:
    vmlinuz = pathlib.Path(sbtmp) / "vmlinuz"
    pem = pathlib.Path(sbtmp) / "ublue.pem"
    with vmlinuz.open("wb") as out:
        subprocess.run(
            ["bash", "-c",
             f"rpm2cpio {ogc_core} | cpio -i --to-stdout --quiet ./lib/modules/{kver}/vmlinuz"],
            stdout=out, check=True,
        )
    subprocess.run(
        ["openssl", "x509", "-inform", "DER", "-in",
         str(pathlib.Path(root) / "packaging/ublue-kernel-signing.der"),
         "-out", str(pem)],
        check=True,
    )
    subprocess.run(["sbverify", "--cert", str(pem), str(vmlinuz)], check=True)

core_scripts = rpm_scripts(ogc_core)
assert f"/bin/kernel-install add {kver}" in core_scripts, core_scripts
assert f"/bin/kernel-install remove {kver}" in core_scripts, core_scripts
assert "grubby --set-default" in core_scripts, core_scripts
assert "/sbin/depmod -a" in rpm_scripts(ogc_modules)

# No old-name OGC RPM may exist in the local repo inputs.
for old in root + "/build/rpmbuild/RPMS/x86_64/kernel-[0-9]*.rpm",:
    assert not glob.glob(old), glob.glob(old)
assert not glob.glob(root + "/build/rpmbuild/RPMS/x86_64/kernel-devel-matched-*.rpm")
assert not glob.glob(root + "/build/rpmbuild/RPMS/x86_64/kernel-devel-[0-9]*.rpm")

print("ok: remix RPM file lists, requirements, and kernel-ogc split")
PY

# ISO contents and checksum embedded by mkksiso.
xorriso -osirrox on -indev "$ISO" -extract /fedora-kwe-remix.ks "$TMP/fedora-kwe-remix.ks" >/dev/null 2>&1 \
    || fail "kickstart not present at ISO root"
diff -u "$KS" "$TMP/fedora-kwe-remix.ks" || fail "ISO kickstart differs from source"
ok "kickstart embedded in ISO"

xorriso -osirrox on -indev "$ISO" -extract /kwe-remix-repo/repodata/repomd.xml "$TMP/repomd.xml" >/dev/null 2>&1 \
    || fail "local repo metadata missing from ISO"
ok "local RPM repo embedded in ISO"

xorriso -indev "$ISO" -find /kwe-remix-repo -maxdepth 1 -type f 2>/dev/null \
    | grep -Eq "/kernel-ogc-(core-|modules-|devel-)?[0-9]" \
    || fail "kernel-ogc RPMs missing from the embedded ISO repo"
xorriso -indev "$ISO" -find /kwe-remix-repo -maxdepth 1 -type f 2>/dev/null \
    | grep -Eq "/kernel-ogc-core-[0-9]" \
    || fail "kernel-ogc-core RPM missing from the embedded ISO repo"
if xorriso -indev "$ISO" -find /kwe-remix-repo -maxdepth 1 -type f 2>/dev/null \
    | grep -Eq "/(kernel-core|kernel-modules|kernel-devel)-[0-9].*ogc"; then
    fail "old same-name OGC kernel RPM found in the embedded ISO repo"
fi
xorriso -indev "$ISO" -find /kwe-remix-repo -maxdepth 1 -type f 2>/dev/null \
    | grep -Eq "/fedora-kwe-remix-grub-theme-[0-9]" \
    || fail "grub theme RPM missing from the embedded ISO repo"
xorriso -indev "$ISO" -find /kwe-remix-repo -maxdepth 1 -type f 2>/dev/null \
    | grep -Eq "/weecrag-kwe-welcome-[0-9]" \
    || fail "KWE Welcome RPM missing from the embedded ISO repo"
xorriso -indev "$ISO" -find /kwe-remix-repo -maxdepth 1 -type f 2>/dev/null \
    | grep -Eq "/weecrag-system-loadout-[0-9]" \
    || fail "KWE System Loadout RPM missing from the embedded ISO repo"
if xorriso -indev "$ISO" -find /kwe-remix-repo -maxdepth 1 -type f 2>/dev/null \
    | grep -Eq "/lgl-system-loadout-[0-9]"; then
    fail "old lgl-system-loadout RPM found in the embedded ISO repo"
fi
ok "kernel-ogc family, KWE Welcome, KWE System Loadout and GRUB theme embedded in ISO repo (no old OGC kernel names)"

# Check that the kernel command line points at the embedded kickstart.
xorriso -indev "$ISO" -find / -maxdepth 4 -type f -name 'grub.cfg' 2>/dev/null | tr -d "'" > "$TMP/grub_paths"
found_ks=0
while IFS= read -r path; do
    [ -n "$path" ] || continue
    out="$TMP/$(basename "$path").$(echo "$path" | tr '/' '_')"
    if xorriso -osirrox on -indev "$ISO" -extract "$path" "$out" >/dev/null 2>&1; then
        if grep -q 'inst.ks=hd:LABEL=FEDORA-KWE-REMIX-45:/fedora-kwe-remix.ks' "$out"; then
            found_ks=1
            break
        fi
    fi
done < "$TMP/grub_paths"
[ "$found_ks" -eq 1 ] || fail "inst.ks argument not found in ISO GRUB config"
ok "GRUB points at embedded kickstart"

xorriso -indev "$ISO" -report_el_torito plain > "$TMP/eltorito.txt" 2>/dev/null || true
grep -q 'El Torito boot img' "$TMP/eltorito.txt" || fail "ISO does not look bootable"
grep -q 'UEFI' "$TMP/eltorito.txt" || fail "ISO lacks a UEFI boot image"
ok "BIOS and UEFI boot images present"

checkisomd5 --verbose "$ISO" >/dev/null || fail "embedded ISO md5 check failed"
ok "ISO md5 check"

# Static sanity of the shell/python sources shipped by the packages.
bash -n "$ROOT/packages/fedora-kwe-remix-desktop/greeter-setup"
bash -n "$ROOT/packages/fedora-kwe-remix-kernel/ensure-ogc-default"
sh -n "$ROOT/packages/fedora-kwe-remix-kernel/kwe"
bash -n "$ROOT/packages/fedora-kwe-remix-grub-theme/retitle-bls"
bash -n "$ROOT/packages/fedora-kwe-remix-grub-theme/configure-grub-theme"
bash -n "$ROOT/packages/fedora-kwe-remix-grub-theme/99-fedora-kwe-remix-title.install"
bash -n "$ROOT/scripts/build-ogc-rpms.sh"
# GRUB's proportional parser only accepts integer percentages (optionally with
# pixel offsets); a decimal such as 12.5% makes the whole theme fall back to
# the stock text menu.
if grep -Eq '[0-9]+\.[0-9]+%' "$ROOT/packages/fedora-kwe-remix-grub-theme/theme/theme.txt"; then
    echo "FAIL: decimal percentage in GRUB theme.txt" >&2
    exit 1
fi
grep -q 'title-text: ""' "$ROOT/packages/fedora-kwe-remix-grub-theme/theme/theme.txt" \
    || { echo "FAIL: theme does not hide the default GRUB title" >&2; exit 1; }
bash -n "$ROOT/scripts/build-rpms.sh" "$ROOT/scripts/fetch-inputs.sh" "$ROOT/scripts/build-iso.sh" \
    "$ROOT/scripts/validate.sh" "$ROOT/tests/validate-kickstart.sh"
python3 -m py_compile "$ROOT/src/remixctl/remixctl" \
    "$ROOT/scripts/fetch-ogc-rpms.py" "$ROOT/scripts/build-grub-theme-assets.py" \
    "$ROOT/scripts/make-remix-update-manifest.py" \
    "$ROOT/scripts/release-needed.py" "$ROOT/scripts/next-release-sequence.py"
python3 -m unittest discover -s "$ROOT/tests" -p 'test_*.py'
ok "source syntax and update pipeline tests"

echo
echo "All validation checks passed."
