#!/usr/bin/env python3
"""Print the next Fedora KWEEMIX update sequence number.

The sequence is derived from every GitHub Release (including drafts) whose tag
matches update-45-<number> or whose title matches the release workflow's
"Fedora KWEEMIX update <number>" (or legacy "Fedora KWE Remix update
<number>") pattern. API failures are fatal: silently
falling back to sequence 1 could create a release older than clients already
have applied.
"""

from __future__ import annotations

import argparse
import json
import os
import re
import sys
import urllib.error
import urllib.request
from typing import Any

TAG_PATTERN = re.compile(r"update-45-(\d+)")
TITLE_PATTERN = re.compile(r"Fedora (?:KWE Remix|KWEEMIX) update (\d+)")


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


def next_sequence(releases: list[dict[str, Any]]) -> int:
    numbers: list[int] = []
    for release in releases:
        for key, pattern in (
            ("tag_name", TAG_PATTERN),
            ("name", TITLE_PATTERN),
        ):
            match = pattern.fullmatch(str(release.get(key) or ""))
            if match:
                numbers.append(int(match.group(1)))
    return max(numbers, default=0) + 1


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument(
        "--repo", default=os.environ.get("GITHUB_REPOSITORY", "")
    )
    parser.add_argument(
        "--api-url",
        default=os.environ.get("GITHUB_API_URL", "https://api.github.com"),
    )
    args = parser.parse_args()
    token = os.environ.get("GH_TOKEN") or os.environ.get("GITHUB_TOKEN") or ""
    releases = fetch_releases(args.repo, token, args.api_url)
    print(next_sequence(releases))
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except Exception as exc:  # noqa: BLE001 - CLI error reporting
        print(f"next-release-sequence: error: {exc}", file=sys.stderr)
        raise SystemExit(1)
