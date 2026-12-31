import functools
import hashlib
import http.server
import importlib.machinery
import importlib.util
import json
import shutil
import subprocess
import sys
import tempfile
import threading
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parent.parent
REMIXCTL_PATH = ROOT / "src" / "remixctl" / "remixctl"
MANIFEST_SCRIPT = ROOT / "scripts" / "make-remix-update-manifest.py"


def load_remixctl():
    loader = importlib.machinery.SourceFileLoader("remixctl_module", str(REMIXCTL_PATH))
    spec = importlib.util.spec_from_loader("remixctl_module", loader)
    module = importlib.util.module_from_spec(spec)
    loader.exec_module(module)
    return module


def make_manifest(payload: bytes = b"fake rpm payload", **overrides):
    base = {
        "schema": 1,
        "sequence": 7,
        "release_tag": "update-45-7",
        "fedora": "45",
        "created_at": "2026-12-29T00:00:00Z",
        "packages": [
            {
                "name": "weecrag-kwe-welcome",
                "evr": "2.7.0-1.fc45",
                "arch": "x86_64",
                "filename": "weecrag-kwe-welcome-2.7.0-1.fc45.x86_64.rpm",
                "sha256": hashlib.sha256(payload).hexdigest(),
                "size": len(payload),
                "requires_reboot": False,
            }
        ],
    }
    base.update(overrides)
    return base


class QuietHandler(http.server.SimpleHTTPRequestHandler):
    def log_message(self, *args):
        pass


class UpdatePipelineTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.mod = load_remixctl()
        if shutil.which("minisign") is None:
            raise unittest.SkipTest("minisign is not installed")

    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix="kwe-update-test-")
        self.path = Path(self.temp.name)
        subprocess.run(
            ["minisign", "-G", "-W", "-p", str(self.path / "pub"), "-s", str(self.path / "sec")],
            check=True, capture_output=True,
        )
        self.pub = self.path / "pub"
        self.sec = self.path / "sec"
        self.payload = b"fake rpm payload"
        self.payload_name = "weecrag-kwe-welcome-2.7.0-1.fc45.x86_64.rpm"
        (self.path / self.payload_name).write_bytes(self.payload)

    def tearDown(self):
        self.temp.cleanup()

    def start_server(self):
        handler = functools.partial(QuietHandler, directory=str(self.path))
        server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), handler)
        thread = threading.Thread(target=server.serve_forever, daemon=True)
        thread.start()
        self.addCleanup(server.server_close)
        self.addCleanup(server.shutdown)
        return server

    def sign(self, manifest_path: Path, sig_path: Path):
        proc = subprocess.run(
            ["minisign", "-S", "-s", str(self.sec), "-m", str(manifest_path), "-x", str(sig_path)],
            capture_output=True, text=True,
        )
        self.assertEqual(proc.returncode, 0, proc.stderr)

    def publish_manifest(self, server, manifest: dict, name: str = "remix-update.json") -> str:
        manifest_path = self.path / name
        sig_path = self.path / (name + ".minisig")
        manifest_path.write_text(json.dumps(manifest), encoding="utf-8")
        self.sign(manifest_path, sig_path)
        return f"http://127.0.0.1:{server.server_port}/{name}"

    def test_validate_manifest(self):
        manifest = self.mod.validate_manifest(make_manifest())
        self.assertEqual(manifest["sequence"], 7)
        with self.assertRaises(self.mod.RemixError):
            self.mod.validate_manifest(make_manifest(sequence=0))
        with self.assertRaises(self.mod.RemixError):
            self.mod.validate_manifest(make_manifest(fedora="44"))
        with self.assertRaises(self.mod.RemixError):
            self.mod.validate_manifest(make_manifest(release_tag="../bad"))
        bad = make_manifest()
        bad["packages"][0]["name"] = "not-remix"
        with self.assertRaises(self.mod.RemixError):
            self.mod.validate_manifest(bad)
        bad = make_manifest()
        bad["packages"][0]["filename"] = "../escape.rpm"
        with self.assertRaises(self.mod.RemixError):
            self.mod.validate_manifest(bad)
        bad = make_manifest()
        bad["packages"][0]["sha256"] = "not-a-hash"
        with self.assertRaises(self.mod.RemixError):
            self.mod.validate_manifest(bad)
        bad = make_manifest()
        bad["packages"][0]["requires_reboot"] = "yes"
        with self.assertRaises(self.mod.RemixError):
            self.mod.validate_manifest(bad)

    def test_minisign_verify_and_tamper(self):
        manifest_path = self.path / "remix-update.json"
        sig_path = self.path / "remix-update.json.minisig"
        manifest_path.write_text(json.dumps(make_manifest()), encoding="utf-8")
        self.sign(manifest_path, sig_path)
        self.mod.verify_minisign(manifest_path, sig_path, self.pub)
        manifest_path.write_text(json.dumps(make_manifest(sequence=8)), encoding="utf-8")
        with self.assertRaises(self.mod.RemixError):
            self.mod.verify_minisign(manifest_path, sig_path, self.pub)

    def test_fetch_manifest_over_http(self):
        server = self.start_server()
        url = self.publish_manifest(server, make_manifest())
        manifest = self.mod.fetch_update_manifest(url, self.pub)
        self.assertEqual(manifest["sequence"], 7)
        self.assertEqual(manifest["_manifest_url"], url)

    def test_fetch_manifest_allows_not_found_to_skip_update(self):
        server = self.start_server()
        url = f"http://127.0.0.1:{server.server_port}/missing-remix-update.json"
        with self.assertRaises(self.mod.RemixUpdateNotFound):
            self.mod.fetch_update_manifest(url, self.pub)
        with mock.patch.object(self.mod, "installed_evr", side_effect=AssertionError("no package checks")), \
             mock.patch.object(self.mod, "VERSIONLOCK_PATH", self.path / "versionlock.toml"):
            updated = self.mod.perform_remix_update(
                manifest_url=url, public_key_path=self.pub,
                state_path=self.path / "applied-update.json"
            )
        self.assertFalse(updated)

    def test_fetch_manifest_rejects_bad_signature(self):
        server = self.start_server()
        url = self.publish_manifest(server, make_manifest())
        other_dir = self.path / "other"
        other_dir.mkdir()
        subprocess.run(
            ["minisign", "-G", "-W", "-p", str(other_dir / "pub"), "-s", str(other_dir / "sec")],
            check=True, capture_output=True,
        )
        with self.assertRaises(self.mod.RemixError):
            self.mod.fetch_update_manifest(url, other_dir / "pub")

    def test_compare_evr_and_state(self):
        self.assertLess(self.mod.compare_evr("1.0-1.fc45", "1.0-2.fc45"), 0)
        self.assertEqual(self.mod.compare_evr("2.6.1-1.fc45", "2.6.1-1.fc45"), 0)
        self.assertGreater(self.mod.compare_evr("2.7.0-1.fc45", "2.6.1-1.fc45"), 0)
        state_path = self.path / "applied.json"
        self.assertEqual(self.mod.load_applied_state(state_path)["sequence"], 0)
        manifest = self.mod.validate_manifest(make_manifest())
        self.mod.write_applied_state(manifest, state_path)
        state = json.loads(state_path.read_text(encoding="utf-8"))
        self.assertEqual(state["sequence"], 7)
        self.assertEqual(state["release_tag"], "update-45-7")
        state_path.write_text('{"sequence": true}', encoding="utf-8")
        with self.assertRaises(self.mod.RemixError):
            self.mod.load_applied_state(state_path)

    def test_installed_evr_chooses_newest_of_multiple_kernel_versions(self):
        fake = subprocess.CompletedProcess(
            ["rpm"], 0, "7.3.9-ogc2.1.fc45\n7.3.12-ogc2.2.fc45\n7.3.10-ogc2.1.fc45\n", ""
        )
        original_run = self.mod.run

        def fake_run(command, *, capture=False, check=True, timeout=None):
            if command[0] == "rpm" and "-q" in command:
                return fake
            return original_run(command, capture=capture, check=check, timeout=timeout)

        with mock.patch.object(self.mod, "run", side_effect=fake_run):
            self.assertEqual(self.mod.installed_evr("kernel-ogc"), "7.3.12-ogc2.2.fc45")

    def _optional_manifest(self, **overrides):
        return make_manifest(self.payload, **overrides)

    def test_perform_update_installs_and_relocks(self):
        server = self.start_server()
        url = self.publish_manifest(server, self._optional_manifest())
        lock_path = self.path / "versionlock.toml"
        old_lock = self.mod._render_versionlock([
            {
                "name": "keepme",
                "comment": "user lock",
                "conditions": [{"key": "evr", "comparator": "=", "value": "1.0-1.fc45"}],
            },
            {
                "name": "weecrag-kwe-welcome",
                "comment": "Fedora KWEEMIX version lock",
                "conditions": [{"key": "evr", "comparator": "=", "value": "2.6.1-1.fc45"}],
            },
        ])
        lock_path.write_text(old_lock, encoding="utf-8")
        state_path = self.path / "applied-update.json"
        original_run = self.mod.run
        calls = []

        def fake_run(command, *, capture=False, check=True, timeout=None):
            calls.append(command)
            if command[0] == "dnf":
                return subprocess.CompletedProcess(command, 0, "", "")
            return original_run(command, capture=capture, check=check, timeout=timeout)

        with mock.patch.object(self.mod, "VERSIONLOCK_PATH", lock_path), \
             mock.patch.object(self.mod, "installed_packages",
                               return_value=[("keepme", "1.0-1.fc45"),
                                             ("weecrag-kwe-welcome", "2.7.0-1.fc45")]), \
             mock.patch.object(self.mod, "require_root", lambda: None), \
             mock.patch.object(self.mod, "installed_evr", return_value="2.6.1-1.fc45"), \
             mock.patch.object(self.mod, "_rpm_identity",
                               return_value=("weecrag-kwe-welcome", "2.7.0-1.fc45", "x86_64")), \
             mock.patch.object(self.mod, "run", side_effect=fake_run):
            updated = self.mod.perform_remix_update(
                manifest_url=url, public_key_path=self.pub, state_path=state_path
            )

        self.assertTrue(updated)
        dnf_calls = [c for c in calls if c[0] == "dnf"]
        self.assertEqual(len(dnf_calls), 1)
        self.assertEqual(dnf_calls[0][:3], ["dnf", "install", "-y"])
        new_lock = lock_path.read_text(encoding="utf-8")
        self.assertIn('name = "keepme"', new_lock)
        self.assertIn('name = "weecrag-kwe-welcome"', new_lock)
        self.assertIn('value = "2.7.0-1.fc45"', new_lock)
        self.assertNotIn('value = "2.6.1-1.fc45"', new_lock)
        state = json.loads(state_path.read_text(encoding="utf-8"))
        self.assertEqual(state["sequence"], 7)
        self.assertEqual(state["packages"][0]["name"], "weecrag-kwe-welcome")

    def test_perform_update_rejects_hash_mismatch_before_touching_locks(self):
        server = self.start_server()
        manifest = self._optional_manifest()
        manifest["packages"][0]["sha256"] = "0" * 64
        url = self.publish_manifest(server, manifest)
        lock_path = self.path / "versionlock.toml"
        old_lock = 'version = "1.0"\n\n[[packages]]\nname = "keepme"\n'
        lock_path.write_text(old_lock, encoding="utf-8")
        state_path = self.path / "applied-update.json"
        with mock.patch.object(self.mod, "VERSIONLOCK_PATH", lock_path), \
             mock.patch.object(self.mod, "installed_evr", return_value="2.6.1-1.fc45"), \
             mock.patch.object(self.mod, "_rpm_identity",
                               return_value=("weecrag-kwe-welcome", "2.7.0-1.fc45", "x86_64")):
            with self.assertRaises(self.mod.RemixError):
                self.mod.perform_remix_update(
                    manifest_url=url, public_key_path=self.pub, state_path=state_path
                )
        self.assertEqual(lock_path.read_text(encoding="utf-8"), old_lock)
        self.assertFalse(state_path.exists())

    def test_perform_update_restores_locks_when_dnf_fails(self):
        server = self.start_server()
        url = self.publish_manifest(server, self._optional_manifest())
        lock_path = self.path / "versionlock.toml"
        old_lock = self.mod._render_versionlock([
            {
                "name": "keepme",
                "conditions": [{"key": "evr", "comparator": "=", "value": "1.0-1.fc45"}],
            },
            {
                "name": "weecrag-kwe-welcome",
                "conditions": [{"key": "evr", "comparator": "=", "value": "2.6.1-1.fc45"}],
            },
        ])
        lock_path.write_text(old_lock, encoding="utf-8")
        state_path = self.path / "applied-update.json"
        original_run = self.mod.run

        def fake_run(command, *, capture=False, check=True, timeout=None):
            if command[0] == "dnf":
                raise self.mod.RemixError("simulated dnf failure")
            return original_run(command, capture=capture, check=check, timeout=timeout)

        with mock.patch.object(self.mod, "VERSIONLOCK_PATH", lock_path), \
             mock.patch.object(self.mod, "installed_evr", return_value="2.6.1-1.fc45"), \
             mock.patch.object(self.mod, "_rpm_identity",
                               return_value=("weecrag-kwe-welcome", "2.7.0-1.fc45", "x86_64")), \
             mock.patch.object(self.mod, "run", side_effect=fake_run):
            with self.assertRaises(self.mod.RemixError):
                self.mod.perform_remix_update(
                    manifest_url=url, public_key_path=self.pub, state_path=state_path
                )
        self.assertEqual(lock_path.read_text(encoding="utf-8"), old_lock)
        self.assertFalse(state_path.exists())

    def test_perform_update_skips_already_applied_sequence(self):
        server = self.start_server()
        url = self.publish_manifest(server, self._optional_manifest())
        state_path = self.path / "applied-update.json"
        state_path.write_text(json.dumps({"sequence": 7}), encoding="utf-8")
        original_run = self.mod.run

        def fake_run(command, *, capture=False, check=True, timeout=None):
            if command[0] == "dnf":
                self.fail("dnf must not run for an already applied sequence")
            return original_run(command, capture=capture, check=check, timeout=timeout)

        with mock.patch.object(self.mod, "run", side_effect=fake_run):
            updated = self.mod.perform_remix_update(
                manifest_url=url, public_key_path=self.pub, state_path=state_path
            )
        self.assertFalse(updated)

    def test_secureboot_enrollment_uses_mokutil_hash_file(self):
        cert = self.path / "cert.der"
        cert.write_bytes(b"fake der")
        original_run = self.mod.run
        calls = []

        def fake_run(command, *, capture=False, check=True, timeout=None):
            calls.append(command)
            if "--generate-hash=kweemix" in command:
                return subprocess.CompletedProcess(command, 0, "$6$fakehash\n", "")
            return subprocess.CompletedProcess(command, 0, "", "")

        with mock.patch.object(self.mod.shutil, "which", return_value="/usr/bin/mokutil"), \
             mock.patch.object(self.mod, "secure_boot_enabled", return_value=True), \
             mock.patch.object(self.mod, "kernel_cert_enrolled", return_value=False), \
             mock.patch.object(self.mod, "require_root", lambda: None), \
             mock.patch.object(self.mod, "run", side_effect=fake_run):
            self.mod.queue_kernel_cert_enrollment(cert, "kweemix")

        import_call = next(c for c in calls if "--import" in c)
        self.assertEqual(import_call[:3], ["/usr/bin/mokutil", "--import", str(cert)])
        self.assertIn("--hash-file", import_call)
        self.assertTrue(import_call[-1].startswith("/tmp/kwe-mok-hash-"))

    def test_manifest_generator_from_rpm(self):
        if shutil.which("rpmbuild") is None:
            self.skipTest("rpmbuild is not installed")
        top = self.path / "rpmbuild"
        for sub in ("BUILD", "BUILDROOT", "RPMS", "SOURCES", "SPECS", "SRPMS"):
            (top / sub).mkdir(parents=True)
        spec = top / "SPECS" / "testpkg.spec"
        spec.write_text(
            "Name: fedora-kwe-remix-testpkg\n"
            "Version: 45\n"
            "Release: 1%{?dist}\n"
            "Summary: test package\n"
            "License: MIT\n"
            "BuildArch: noarch\n"
            "%description\nTest.\n"
            "%install\nmkdir -p %{buildroot}/usr/share/fedora-kwe-remix-testpkg\n"
            "echo test > %{buildroot}/usr/share/fedora-kwe-remix-testpkg/test\n"
            "%files\n/usr/share/fedora-kwe-remix-testpkg/test\n",
            encoding="utf-8",
        )
        subprocess.run(
            ["rpmbuild", "-bb", "--define", f"_topdir {top}", str(spec)],
            check=True, capture_output=True, text=True,
        )
        rpm = next((top / "RPMS" / "noarch").glob("*.rpm"))
        assets = self.path / "assets"
        assets.mkdir()
        shutil.copy2(rpm, assets / rpm.name)
        output = self.path / "remix-update.json"
        proc = subprocess.run(
            [
                sys.executable, str(MANIFEST_SCRIPT),
                "--assets-dir", str(assets),
                "--output", str(output),
                "--sequence", "3",
                "--release-tag", "update-45-3",
                "--created-at", "2026-12-29T00:00:00Z",
            ],
            capture_output=True, text=True,
        )
        self.assertEqual(proc.returncode, 0, proc.stderr)
        manifest = json.loads(output.read_text(encoding="utf-8"))
        self.assertEqual(manifest["sequence"], 3)
        self.assertEqual(manifest["fedora"], "45")
        self.assertEqual(len(manifest["packages"]), 1)
        entry = manifest["packages"][0]
        self.assertEqual(entry["name"], "fedora-kwe-remix-testpkg")
        self.assertEqual(entry["arch"], "noarch")
        self.assertEqual(entry["filename"], rpm.name)
        self.assertEqual(entry["size"], rpm.stat().st_size)
        self.assertEqual(entry["sha256"], hashlib.sha256(rpm.read_bytes()).hexdigest())
        self.assertFalse(entry["requires_reboot"])


if __name__ == "__main__":
    unittest.main()
