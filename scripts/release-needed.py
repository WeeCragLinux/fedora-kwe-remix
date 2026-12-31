#!/usr/bin/env python3
"""Check whether a manual remix release is needed for OGC or KineticWE.

Prints "true" or "false" on stdout. Diagnostics go to stderr.

- Any existing draft release blocks another draft so the same update is not
  drafted repeatedly while the maintainer is reviewing it.
- The latest published release's signed manifest is compared with the newly
  fetched OGC kernel EVR or with current KineticWE COPR package EVRs.
"""

from __future__ import annotations

import argparse
import json
import os
import re
import subprocess
import sys
import urllib.error
import urllib.request
from typing import Any

KINETICWE_PACKAGES = (
    "kineticwe",
    "kineticwe-noctalia",
    "kineticwe-greeter",
    "xdg-desktop-portal-kwe",
)
MAX_MANIFEST_BYTES = 256 * 1024


def fetch_releases(repo: str, token: str, api_url: str) -> list[dict[str, Any]]:
    if not repo or "/" not in repo:
        raise RuntimeError("repository must be in owner/name form")
    url = f"{api_url.rstrip('/')}/repos/{repo}/releases?per_page=100"
    headers = {
        "Accept": "application/vnd.github+json",
        "User-Agent": "kwe-remix-release",
    }
    if token:
        headers["Authorization"] = "Bearer " + token
    request = urllib.request.Request(url, headers=headers)
    try:
        with urllib.request.urlopen(request, timeout=30) as response:
            payload = json.load(response)
    except (urllib.error.URLError, OSError, json.JSONDecodeError) as exc:
        raise RuntimeError(f"could not list GitHub releases: {exc}") from exc
    if not isinstance(payload, list):
        raise RuntimeError("GitHub releases API returned an unexpected payload")
    return [item for item in payload if isinstance(item, dict)]


def has_pending_draft(releases: list[dict[str, Any]]) -> bool:
    return any(bool(release.get("draft")) for release in releases)


def latest_published_manifest_asset(
    releases: list[dict[str, Any]],
) -> dict[str, Any] | None:
    for release in releases:
        if release.get("draft") or release.get("prerelease"):
            continue
        for asset in release.get("assets") or []:
            if isinstance(asset, dict) and asset.get("name") == "remix-update.json":
                return asset
    return None


def fetch_manifest(asset: dict[str, Any], token: str) -> dict[str, Any]:
    url = str(asset.get("url") or asset.get("browser_download_url") or "")
    if not url:
        raise RuntimeError("latest release manifest asset has no download URL")
    headers = {
        "Accept": "application/octet-stream",
        "User-Agent": "kwe-remix-release",
    }
    if token:
        headers["Authorization"] = "Bearer " + token
    request = urllib.request.Request(url, headers=headers)
    try:
        with urllib.request.urlopen(request, timeout=60) as response:
            raw = response.read(MAX_MANIFEST_BYTES + 1)
    except (urllib.error.URLError, OSError) as exc:
        raise RuntimeError(f"could not download published manifest: {exc}") from exc
    if len(raw) > MAX_MANIFEST_BYTES:
        raise RuntimeError("published manifest is unexpectedly large")
    try:
        manifest = json.loads(raw.decode("utf-8"))
    except (UnicodeDecodeError, json.JSONDecodeError) as exc:
        raise RuntimeError(f"published manifest is not valid JSON: {exc}") from exc
    if not isinstance(manifest, dict) or not isinstance(manifest.get("packages"), list):
        raise RuntimeError("published manifest has no package list")
    return manifest


def manifest_package_evrs(manifest: dict[str, Any]) -> dict[str, str]:
    evrs: dict[str, str] = {}
    for entry in manifest.get("packages", []):
        if isinstance(entry, dict) and isinstance(entry.get("name"), str):
            evrs[entry["name"]] = str(entry.get("evr") or "")
    return evrs


def base_ogc_evr(evr: str) -> str:
    """Strip the KWEEMIX .kweN repackaging suffix from a kernel-ogc EVR."""
    return re.sub(r"\.kwe\d+$", "", evr)


def query_kineticwe_evrs() -> dict[str, str]:
    command = [
        "dnf", "-q", "repoquery", "--latest-limit", "1", "--arch", "x86_64",
        "--qf", "%{name}\\t%{evr}\\n", *KINETICWE_PACKAGES,
    ]
    try:
        proc = subprocess.run(
            command, text=True, capture_output=True, timeout=300
        )
    except FileNotFoundError as exc:
        raise RuntimeError("dnf is required for the KineticWE check") from exc
    except subprocess.TimeoutExpired as exc:
        raise RuntimeError("dnf repoquery timed out") from exc
    if proc.returncode != 0:
        detail = (proc.stderr or proc.stdout or "").strip()
        raise RuntimeError(f"dnf repoquery failed: {detail}")
    evrs: dict[str, str] = {}
    for line in proc.stdout.splitlines():
        if "\t" not in line:
            continue
        name, evr = line.split("\t", 1)
        if name.strip() in KINETICWE_PACKAGES and evr.strip():
            evrs[name.strip()] = evr.strip()
    missing = [name for name in KINETICWE_PACKAGES if name not in evrs]
    if missing:
        raise RuntimeError(f"dnf repoquery did not find KineticWE packages: {missing}")
    return evrs


def release_needed(
    *,
    component: str,
    kernel_release: str,
    releases: list[dict[str, Any]],
    published_manifest: dict[str, Any] | None,
    kineticwe_evrs: dict[str, str] | None,
) -> bool:
    if has_pending_draft(releases):
        print(
            "Draft release already exists; publish or delete it before "
            "creating another draft.",
            file=sys.stderr,
        )
        return False
    if published_manifest is None:
        print("No published release with a remix-update.json manifest yet.", file=sys.stderr)
        return True
    actual = manifest_package_evrs(published_manifest)
    if component == "ogc":
        expected = (
            kernel_release[: -len(".x86_64")]
            if kernel_release.endswith(".x86_64")
            else kernel_release
        )
        current = actual.get("kernel-ogc")
        current_base = base_ogc_evr(current or "")
        print(
            f"Published kernel-ogc EVR: {current} (base {current_base}); "
            f"fetched OGC kernel: {expected}",
            file=sys.stderr,
        )
        return current_base != expected
    if component == "kineticwe":
        if not kineticwe_evrs:
            raise RuntimeError("KineticWE package versions are required")
        changes = []
        for name in KINETICWE_PACKAGES:
            current = actual.get(name)
            desired = kineticwe_evrs.get(name)
            if current != desired:
                changes.append(f"{name}: published={current} COPR={desired}")
        if changes:
            print("KineticWE changes found:\n  " + "\n  ".join(changes), file=sys.stderr)
            return True
        print("KineticWE packages match the latest published manifest.", file=sys.stderr)
        return False
    raise RuntimeError(f"unknown component: {component}")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument(
        "--repo", default=os.environ.get("GITHUB_REPOSITORY", "")
    )
    parser.add_argument(
        "--api-url",
        default=os.environ.get("GITHUB_API_URL", "https://api.github.com"),
    )
    parser.add_argument("--component", choices=("ogc", "kineticwe"), required=True)
    parser.add_argument("--kernel-release", default="")
    args = parser.parse_args()

    token = os.environ.get("GH_TOKEN") or os.environ.get("GITHUB_TOKEN") or ""
    releases = fetch_releases(args.repo, token, args.api_url)
    asset = latest_published_manifest_asset(releases)
    manifest = fetch_manifest(asset, token) if asset else None
    kineticwe_evrs = None
    if args.component == "kineticwe":
        kineticwe_evrs = query_kineticwe_evrs()
    elif not args.kernel_release:
        raise RuntimeError("--kernel-release is required for the OGC check")
    needed = release_needed(
        component=args.component,
        kernel_release=args.kernel_release,
        releases=releases,
        published_manifest=manifest,
        kineticwe_evrs=kineticwe_evrs,
    )
    print("true" if needed else "false")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except Exception as exc:  # noqa: BLE001 - CLI error reporting
        print(f"release-needed: error: {exc}", file=sys.stderr)
        raise SystemExit(1)
