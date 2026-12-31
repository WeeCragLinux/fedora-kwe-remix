#!/usr/bin/env python3
"""Fetch and verify the OGC Fedora kernel RPMs used for kernel-ogc repackaging.

Runs inside the devbox build environment. Downloads the cosign binary once,
verifies the OGC OCI artifact signature, pulls the artifact with skopeo, checks
that the downloaded manifest hash equals the verified digest, and keeps only
the four OGC RPMs needed for the kernel-ogc family:

    kernel, kernel-core, kernel-modules, kernel-devel

The optional kernel-devel-matched, kernel-headers and kernel tools/perf RPMs
from the OGC artifact are intentionally ignored.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
from datetime import datetime, timezone
from pathlib import Path

WANTED = ("kernel-devel", "kernel-modules", "kernel-core", "kernel")
RPM_MAGIC = b"\xed\xab\xee\xdb"


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def run(command: list[str], *, capture: bool = True, check: bool = True) -> subprocess.CompletedProcess[str]:
    proc = subprocess.run(command, text=True, capture_output=capture)
    if check and proc.returncode != 0:
        detail = (proc.stderr or proc.stdout or "").strip()
        raise RuntimeError(
            f"command failed ({proc.returncode}): {' '.join(command)}\n{detail}"
        )
    return proc


def rpm_field(path: Path, query_format: str) -> str:
    return run(["rpm", "-qp", "--qf", query_format, str(path)]).stdout.strip()


def ensure_cosign(root: Path, config: dict) -> Path:
    binary = root / "build/cache/bin/cosign"
    expected = str(config["cosign_sha256"]).lower()
    if binary.is_file() and sha256_file(binary) == expected:
        return binary
    binary.parent.mkdir(parents=True, exist_ok=True)
    tmp = binary.with_suffix(".download")
    print("Downloading cosign for OGC verification...", flush=True)
    run(
        [
            "curl", "-fL", "--retry", "3", "--retry-delay", "2",
            "--connect-timeout", "20", "--max-time", "900",
            "-o", str(tmp), str(config["cosign_url"]),
        ]
    )
    actual = sha256_file(tmp)
    if actual != expected:
        tmp.unlink(missing_ok=True)
        raise RuntimeError(f"cosign SHA-256 mismatch: expected {expected}, got {actual}")
    tmp.chmod(0o755)
    os.replace(tmp, binary)
    return binary


def verify(config: dict, cosign: Path) -> tuple[str, str | None]:
    repository = str(config["repository"])
    digest = str(config.get("digest") or "").strip()
    if digest:
        if not re.fullmatch(r"sha256:[0-9a-f]{64}", digest):
            raise RuntimeError(f"invalid digest in source config: {digest}")
        reference = f"{repository}@{digest}"
        tag: str | None = None
    else:
        tag = str(config["tag"])
        reference = f"{repository}:{tag}"
    proc = run(
        [
            str(cosign), "verify",
            "--certificate-identity-regexp", str(config["cosign_identity_regexp"]),
            "--certificate-oidc-issuer", str(config["cosign_issuer"]),
            reference,
        ]
    )
    entries = json.loads(proc.stdout)
    digests = {
        entry.get("critical", {}).get("image", {}).get("docker-manifest-digest")
        for entry in entries
    }
    digests.discard(None)
    if len(digests) != 1:
        raise RuntimeError(f"expected one verified digest for {reference}, got {digests}")
    verified = digests.pop()
    if digest and verified != digest:
        raise RuntimeError(f"cosign verified {verified}, expected pinned digest {digest}")
    return verified, tag


def existing_ok(outdir: Path, digest: str) -> bool:
    meta_path = outdir / "source.json"
    if not meta_path.is_file():
        return False
    try:
        meta = json.loads(meta_path.read_text(encoding="utf-8"))
    except json.JSONDecodeError:
        return False
    if meta.get("verified_manifest_digest") != digest:
        return False
    packages = meta.get("packages", [])
    if len(packages) != len(WANTED):
        return False
    return all(
        (outdir / item["filename"]).is_file()
        and sha256_file(outdir / item["filename"]) == item["sha256"]
        for item in packages
    )


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--root", default=os.environ.get("KWE_REMIX_ROOT", os.getcwd()))
    args = parser.parse_args()
    root = Path(args.root).resolve()

    source_config_path = root / "packages/fedora-kwe-remix-ogc-kernel/source.json"
    config = json.loads(source_config_path.read_text(encoding="utf-8"))
    cache = root / "build/cache"
    outdir = cache / "ogc-rpms"
    outdir.mkdir(parents=True, exist_ok=True)

    cosign = ensure_cosign(root, config)
    print(f"Verifying {config['repository']} ...", flush=True)
    digest, tag = verify(config, cosign)
    print(f"Verified OGC manifest: {digest}", flush=True)

    if existing_ok(outdir, digest):
        print(f"OGC RPM cache already matches {digest}", flush=True)
        return 0

    work = Path(tempfile.mkdtemp(prefix="ogc-fetch-", dir=str(cache)))
    oci_dir = work / "oci"
    try:
        print("Downloading verified OGC artifact with skopeo...", flush=True)
        run(
            [
                "skopeo", "copy", "--retry-times", "3",
                f"docker://{config['repository']}@{digest}", f"dir:{oci_dir}",
            ]
        )
        manifest_path = oci_dir / "manifest.json"
        actual_manifest = "sha256:" + sha256_file(manifest_path)
        if actual_manifest != digest:
            raise RuntimeError(
                f"downloaded manifest hash {actual_manifest} does not match verified {digest}"
            )
        manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
        layers = manifest.get("layers", [])

        selected: dict[str, tuple[str, dict]] = {}
        for wanted in WANTED:
            matches = []
            for layer in layers:
                title = os.path.basename(
                    str(layer.get("annotations", {}).get("org.opencontainers.image.title", ""))
                )
                if not re.fullmatch(r"[A-Za-z0-9._+~-]+\.rpm", title):
                    continue
                rest = title[len(wanted) + 1 :]
                if title.startswith(wanted + "-") and rest[:1].isdigit():
                    matches.append((title, layer))
            if len(matches) != 1:
                raise RuntimeError(
                    f"expected exactly one {wanted} RPM in OGC artifact, found {len(matches)}"
                )
            selected[wanted] = matches[0]

        packages = []
        for wanted in WANTED:
            filename, layer = selected[wanted]
            layer_digest = str(layer.get("digest", ""))
            if not layer_digest.startswith("sha256:"):
                raise RuntimeError(f"unexpected layer digest for {filename}: {layer_digest}")
            blob = oci_dir / layer_digest.split(":", 1)[1]
            if not blob.is_file():
                raise RuntimeError(f"missing downloaded layer for {filename}")
            with blob.open("rb") as handle:
                if handle.read(4) != RPM_MAGIC:
                    raise RuntimeError(f"layer for {filename} is not a raw RPM")
            packages.append({
                "filename": filename,
                "sha256": sha256_file(blob),
            })
            shutil.copyfile(blob, work / filename)

        # Verify every RPM is readable and collect OGC's kernel release.
        metadata = {
            "schema": 1,
            "fetched_at": datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
            "repository": config["repository"],
            "tag": tag,
            "verified_manifest_digest": digest,
            "packages": [],
        }
        for item in sorted(packages, key=lambda p: p["filename"]):
            path = work / item["filename"]
            nevra = rpm_field(path, "%{NAME}-%{VERSION}-%{RELEASE}.%{ARCH}")
            metadata["packages"].append({**item, "nevra": nevra})

        core = next(p for p in packages if p["filename"].startswith("kernel-core-"))
        metadata["kernel_release"] = rpm_field(work / core["filename"], "%{VERSION}-%{RELEASE}.%{ARCH}")

        # Replace the cache contents only after the complete new set is ready.
        for old in outdir.glob("*.rpm"):
            old.unlink()
        for item in packages:
            shutil.copyfile(work / item["filename"], outdir / item["filename"])
        (outdir / "source.json").write_text(
            json.dumps(metadata, indent=2) + "\n", encoding="utf-8"
        )
        print(f"Cached OGC RPMs ({metadata['kernel_release']}) in {outdir.relative_to(root)}", flush=True)
        return 0
    finally:
        shutil.rmtree(work, ignore_errors=True)


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except Exception as exc:  # noqa: BLE001 - CLI error reporting
        print(f"fetch-ogc-rpms: error: {exc}", file=sys.stderr)
        raise SystemExit(1)
