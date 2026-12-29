#!/usr/bin/env python3
"""Build a signed-update manifest from first-party remix RPM assets.

The manifest is later signed with minisign. All package metadata is read from
the RPM files themselves; nothing is taken from file names alone.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import re
import subprocess
import sys
from datetime import datetime, timezone
from pathlib import Path

KINETICWE = {
    "kineticwe",
    "kineticwe-noctalia",
    "kineticwe-greeter",
    "xdg-desktop-portal-kwe",
}
SYSTEM = {"weecrag-kwe-welcome", "weecrag-system-loadout"}


def is_remix_managed(name: str) -> bool:
    return (
        name.startswith("fedora-kwe-remix-")
        or name in SYSTEM
        or name in KINETICWE
        or name == "kernel-ogc"
        or name.startswith("kernel-ogc-")
    )


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def rpm_fields(path: Path) -> tuple[str, str, str]:
    proc = subprocess.run(
        ["rpm", "-qp", "--qf", "%{NAME}\t%{EVR}\t%{ARCH}", str(path)],
        text=True,
        capture_output=True,
    )
    if proc.returncode != 0:
        raise RuntimeError(f"cannot read RPM metadata: {path}: {proc.stderr.strip()}")
    fields = proc.stdout.strip().split("\t")
    if len(fields) != 3:
        raise RuntimeError(f"unexpected RPM metadata for {path}")
    return fields[0], fields[1], fields[2]


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--assets-dir", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--sequence", required=True, type=int)
    parser.add_argument("--release-tag", required=True)
    parser.add_argument("--fedora", default="45")
    parser.add_argument("--created-at", default="")
    args = parser.parse_args()

    if args.sequence <= 0:
        raise RuntimeError("sequence must be positive")
    if not args.assets_dir.is_dir():
        raise RuntimeError(f"asset directory not found: {args.assets_dir}")
    if not re.fullmatch(r"[A-Za-z0-9._+-]+", args.release_tag):
        raise RuntimeError("invalid release tag")

    packages = []
    seen_names: set[str] = set()
    seen_files: set[str] = set()
    for path in sorted(args.assets_dir.glob("*.rpm")):
        lower = path.name
        if any(token in lower for token in ("debuginfo", "debugsource", "src.rpm")):
            continue
        name, evr, arch = rpm_fields(path)
        if not is_remix_managed(name):
            continue
        if not re.fullmatch(r"[A-Za-z0-9._+~-]+\.rpm", path.name):
            raise RuntimeError(f"unsafe asset filename: {path.name}")
        if name in seen_names or path.name in seen_files:
            raise RuntimeError(f"duplicate package asset: {path.name}")
        seen_names.add(name)
        seen_files.add(path.name)
        requires_reboot = (
            name.startswith("kernel-ogc")
            or name in KINETICWE
            or name == "fedora-kwe-remix-kernel"
        )
        packages.append(
            {
                "name": name,
                "evr": evr,
                "arch": arch,
                "filename": path.name,
                "sha256": sha256_file(path),
                "size": path.stat().st_size,
                "requires_reboot": requires_reboot,
            }
        )

    if not packages:
        raise RuntimeError("no remix-managed RPM assets found")

    package_names = {item["name"] for item in packages}
    for required in ("weecrag-kwe-welcome", "kernel-ogc"):
        if required not in package_names:
            print(
                f"make-remix-update-manifest: warning: {required} not present in asset set",
                file=sys.stderr,
            )

    created_at = args.created_at or datetime.now(timezone.utc).strftime(
        "%Y-%m-%dT%H:%M:%SZ"
    )
    manifest = {
        "schema": 1,
        "sequence": args.sequence,
        "release_tag": args.release_tag,
        "fedora": args.fedora,
        "created_at": created_at,
        "packages": sorted(packages, key=lambda item: item["name"]),
    }
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(
        json.dumps(manifest, indent=2, sort_keys=True) + "\n", encoding="utf-8"
    )
    print(
        f"Wrote {args.output} with {len(packages)} package(s), sequence {args.sequence}"
    )
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except Exception as exc:  # noqa: BLE001
        print(f"make-remix-update-manifest: error: {exc}", file=sys.stderr)
        raise SystemExit(1)
