import contextlib
import functools
import http.server
import importlib.machinery
import importlib.util
import io
import json
import tempfile
import threading
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def load_script(name: str, filename: str):
    loader = importlib.machinery.SourceFileLoader(name, str(ROOT / "scripts" / filename))
    spec = importlib.util.spec_from_loader(name, loader)
    module = importlib.util.module_from_spec(spec)
    loader.exec_module(module)
    return module


class QuietHandler(http.server.SimpleHTTPRequestHandler):
    def log_message(self, *args):
        pass


class ReleaseHelpersTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.sequence = load_script("next_release_sequence", "next-release-sequence.py")
        cls.needed = load_script("release_needed", "release-needed.py")

    def test_next_sequence_uses_tags_and_titles_including_drafts(self):
        releases = [
            {"tag_name": "update-45-4", "name": "Fedora KWEEMIX update 4"},
            {"tag_name": "update-45-9", "name": "custom tag", "draft": True},
            {"tag_name": "custom", "name": "Fedora KWEEMIX update 6"},
            {"tag_name": "old-custom", "name": "Fedora KWE Remix update 8"},
            {"tag_name": "something-else", "name": "other"},
        ]
        self.assertEqual(self.sequence.next_sequence(releases), 10)
        self.assertEqual(self.sequence.next_sequence([]), 1)

    def test_fetch_releases_and_manifest_assets_over_http(self):
        with tempfile.TemporaryDirectory(prefix="kwe-release-test-") as tmp:
            root = Path(tmp)
            manifest = {"schema": 1, "packages": [{"name": "kernel-ogc", "evr": "7.3.9-ogc2.1.fc45"}]}
            manifest_bytes = json.dumps(manifest).encode("utf-8")
            releases_payload = [
                {
                    "tag_name": "update-45-2",
                    "draft": False,
                    "prerelease": False,
                    "assets": [],
                }
            ]

            class Handler(http.server.BaseHTTPRequestHandler):
                def log_message(self, *args):
                    pass

                def do_GET(self):
                    if self.path.startswith("/repos/owner/repo/releases"):
                        body = json.dumps(releases_payload).encode("utf-8")
                        self.send_response(200)
                        self.send_header("Content-Type", "application/json")
                        self.send_header("Content-Length", str(len(body)))
                        self.end_headers()
                        self.wfile.write(body)
                        return
                    if self.path == "/remix-update.json":
                        self.send_response(200)
                        self.send_header("Content-Type", "application/json")
                        self.send_header("Content-Length", str(len(manifest_bytes)))
                        self.end_headers()
                        self.wfile.write(manifest_bytes)
                        return
                    self.send_error(404)

            server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Handler)
            thread = threading.Thread(target=server.serve_forever, daemon=True)
            thread.start()
            self.addCleanup(server.server_close)
            self.addCleanup(server.shutdown)
            api_url = f"http://127.0.0.1:{server.server_port}"
            releases = [
                {
                    "tag_name": "update-45-2",
                    "draft": False,
                    "prerelease": False,
                    "assets": [
                        {
                            "name": "remix-update.json",
                            "url": api_url + "/remix-update.json",
                        }
                    ],
                }
            ]
            fetched = self.needed.fetch_releases("owner/repo", "", api_url)
            self.assertEqual(len(fetched), 1)
            asset = self.needed.latest_published_manifest_asset(releases)
            self.assertIsNotNone(asset)
            loaded = self.needed.fetch_manifest(asset, "")
            self.assertEqual(loaded["packages"][0]["evr"], "7.3.9-ogc2.1.fc45")

    @contextlib.contextmanager
    def captured_stderr(self):
        stream = io.StringIO()
        with contextlib.redirect_stderr(stream):
            yield stream

    def test_release_needed_draft_blocks_check(self):
        manifest = {"packages": [{"name": "kernel-ogc", "evr": "7.3.9-ogc2.1.fc45"}]}
        releases = [{"draft": True}, {"draft": False, "prerelease": False}]
        with self.captured_stderr() as error:
            result = self.needed.release_needed(
                component="ogc",
                kernel_release="7.3.12-ogc2.2.fc45.x86_64",
                releases=releases,
                published_manifest=manifest,
                kineticwe_evrs=None,
            )
        self.assertFalse(result)
        self.assertIn("Draft release already exists", error.getvalue())

    def test_release_needed_ogc_comparison(self):
        manifest = {"packages": [{"name": "kernel-ogc", "evr": "7.3.9-ogc2.1.fc45"}]}
        releases = [{"draft": False, "prerelease": False}]
        with self.captured_stderr():
            same = self.needed.release_needed(
                component="ogc",
                kernel_release="7.3.9-ogc2.1.fc45.x86_64",
                releases=releases,
                published_manifest=manifest,
                kineticwe_evrs=None,
            )
            newer = self.needed.release_needed(
                component="ogc",
                kernel_release="7.3.12-ogc2.2.fc45.x86_64",
                releases=releases,
                published_manifest=manifest,
                kineticwe_evrs=None,
            )
            first = self.needed.release_needed(
                component="ogc",
                kernel_release="7.3.9-ogc2.1.fc45.x86_64",
                releases=releases,
                published_manifest=None,
                kineticwe_evrs=None,
            )
        self.assertFalse(same)
        self.assertTrue(newer)
        self.assertTrue(first)

    def test_release_needed_ogc_ignores_kwe_release_suffix(self):
        manifest = {"packages": [{"name": "kernel-ogc", "evr": "7.3.9-ogc2.1.fc45.kwe1"}]}
        releases = [{"draft": False, "prerelease": False}]
        with self.captured_stderr():
            same = self.needed.release_needed(
                component="ogc",
                kernel_release="7.3.9-ogc2.1.fc45.x86_64",
                releases=releases,
                published_manifest=manifest,
                kineticwe_evrs=None,
            )
            newer = self.needed.release_needed(
                component="ogc",
                kernel_release="7.3.12-ogc2.2.fc45.x86_64",
                releases=releases,
                published_manifest=manifest,
                kineticwe_evrs=None,
            )
        self.assertFalse(same)
        self.assertTrue(newer)
        self.assertEqual(
            self.needed.base_ogc_evr("7.3.9-ogc2.1.fc45.kwe1"),
            "7.3.9-ogc2.1.fc45",
        )

    def test_release_needed_kineticwe_comparison(self):
        packages = {
            "kineticwe": "0.2.3-1.fc45",
            "kineticwe-noctalia": "0.2.3-1.fc45",
            "kineticwe-greeter": "0.2.3-1.fc45",
            "xdg-desktop-portal-kwe": "0.2.3-1.fc45",
        }
        manifest = {
            "packages": [
                {"name": name, "evr": evr} for name, evr in packages.items()
            ]
        }
        releases = [{"draft": False, "prerelease": False}]
        with self.captured_stderr():
            same = self.needed.release_needed(
                component="kineticwe",
                kernel_release="",
                releases=releases,
                published_manifest=manifest,
                kineticwe_evrs=dict(packages),
            )
            changed = dict(packages, kineticwe="0.2.4-1.fc45")
            newer = self.needed.release_needed(
                component="kineticwe",
                kernel_release="",
                releases=releases,
                published_manifest=manifest,
                kineticwe_evrs=changed,
            )
            missing = self.needed.release_needed(
                component="kineticwe",
                kernel_release="",
                releases=releases,
                published_manifest={"packages": []},
                kineticwe_evrs=dict(packages),
            )
        self.assertFalse(same)
        self.assertTrue(newer)
        self.assertTrue(missing)


if __name__ == "__main__":
    unittest.main()
