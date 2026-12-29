#!/bin/bash
# Record the exact inputs and outputs of the current ISO in a lock manifest.
# Runs inside the devbox distrobox; reads only local build artifacts/cache.
set -euo pipefail

if [ ! -e /run/.containerenv ] || [ ! -e /etc/fedora-kwe-remix-devbox ]; then
    echo "ERROR: write-manifest.sh must run inside the devbox distrobox." >&2
    exit 1
fi

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

python3 - "$ROOT" <<'PY'
import hashlib
import json
import pathlib
import subprocess
import sys
from datetime import datetime, timezone

root = pathlib.Path(sys.argv[1])


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()


def nevra(path):
    out = subprocess.check_output(
        ["rpm", "-qp", "--qf", "%{NAME}-%{VERSION}-%{RELEASE}.%{ARCH}", str(path)],
        text=True,
    )
    return out.strip()


iso = root / "out/iso/fedora-kwe-remix-45-x86_64.iso"
if not iso.is_file():
    raise SystemExit(f"missing ISO: {iso}")
base_iso = root / "build/cache/iso/Fedora-Everything-netinst-x86_64-45-1.4.iso"
ogc_source_path = root / "build/cache/ogc-rpms/source.json"
if not ogc_source_path.is_file():
    raise SystemExit(f"missing OGC source metadata: {ogc_source_path}")
ogc_source = json.loads(ogc_source_path.read_text(encoding="utf-8"))

packages = []
for rpm in sorted((root / "build/iso/kwe-remix-repo").glob("*.rpm")):
    packages.append({
        "nevra": nevra(rpm),
        "sha256": sha256(rpm),
    })

lock = {
    "schema": 2,
    "name": "fedora-kwe-remix",
    "version": "45",
    "generated_at": datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
    "wallpaper": {
        "source": "assets/wallpaper-default.png",
        "installed_path": "/usr/share/wallpapers/fedora-kwe-remix/default.png",
        "sha256": sha256(root / "assets/wallpaper-default.png"),
    },
    "fedora_base": {
        "iso": base_iso.name,
        "sha256": sha256(base_iso),
    },
    "iso": {
        "path": str(iso.relative_to(root)),
        "size_bytes": iso.stat().st_size,
        "sha256": sha256(iso),
    },
    "ogc_kernel_source": ogc_source,
    "packages": packages,
}
out = root / "manifests/fedora-kwe-remix.lock"
out.write_text(json.dumps(lock, indent=2) + "\n", encoding="utf-8")
print(f"wrote {out.relative_to(root)}")
PY
