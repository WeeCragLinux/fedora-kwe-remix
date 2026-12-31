#!/usr/bin/env python3
"""Fetch and verify the Universal Blue-signed OGC kernel RPMs.

Runs inside the devbox build environment. Verifies the Universal Blue akmods
OCI image with cosign using the pinned public key, downloads the pinned image
digest with skopeo, extracts the four OGC kernel RPMs, and verifies the signed
vmlinuz against the pinned Universal Blue kernel-signing certificate.

Universal Blue signs the OGC kernel with the same kernel-signing key used by
Bazzite/Universal Blue. KWEEMIX repackages those signed binaries as kernel-ogc.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import shlex
import shutil
import subprocess
import sys
import tarfile
import tempfile
from datetime import datetime, timezone
from pathlib import Path

WANTED = ("kernel", "kernel-core", "kernel-modules", "kernel-devel")
RPM_MAGIC = b"\xed\xab\xee\xdb"
RELEASE_PATH = re.compile(
    r"^kernel-rpms/(kernel|kernel-core|kernel-modules|kernel-devel)"
    r"-([0-9][A-Za-z0-9._+~-]*\.x86_64)\.rpm$"
)


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def run(
    command: list[str], *, check: bool = True
) -> subprocess.CompletedProcess[str]:
    proc = subprocess.run(command, text=True, capture_output=True)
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
    print("Downloading cosign for Universal Blue verification...", flush=True)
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


def verify_image(
    image: str, cosign: Path, public_key: Path
) -> str:
    proc = run([str(cosign), "verify", "--key", str(public_key), image])
    try:
        payload = json.loads(proc.stdout)
    except json.JSONDecodeError as exc:
        raise RuntimeError(f"cosign returned invalid JSON: {exc}") from exc
    if not isinstance(payload, list) or not payload:
        raise RuntimeError("cosign returned no verified signatures")

    digests: set[str] = set()
    for entry in payload:
        if not isinstance(entry, dict):
            continue
        critical = entry.get("critical")
        if not isinstance(critical, dict):
            continue
        image_info = critical.get("image")
        if not isinstance(image_info, dict):
            continue
        digest = image_info.get("docker-manifest-digest")
        if isinstance(digest, str) and digest.startswith("sha256:"):
            digests.add(digest)
    if len(digests) != 1:
        raise RuntimeError(
            f"cosign verified an unexpected set of image digests: {sorted(digests)}"
        )
    return digests.pop()


def extract_rpms(
    image: str, digest: str, oci_dir: Path, work: Path
) -> dict[str, Path]:
    repository = image.rsplit(":", 1)[0] if ":" in image.rsplit("/", 1)[-1] else image
    run(
        [
            "skopeo", "copy", "--retry-times", "3",
            f"docker://{repository}@{digest}", f"dir:{oci_dir}",
        ]
    )
    manifest = json.loads((oci_dir / "manifest.json").read_text(encoding="utf-8"))
    layers = manifest.get("layers")
    if not isinstance(layers, list) or not layers:
        raise RuntimeError("akmods image has no layers")

    selected: dict[str, tuple[str, str, bytes]] = {}
    for layer in layers:
        layer_digest = str(layer.get("digest", ""))
        if not layer_digest.startswith("sha256:"):
            continue
        blob = oci_dir / layer_digest.split(":", 1)[1]
        if not blob.is_file():
            continue
        with tarfile.open(blob, "r:*") as archive:
            for member in archive.getmembers():
                if not member.isfile():
                    continue
                match = RELEASE_PATH.fullmatch(member.name.lstrip("./"))
                if not match:
                    continue
                wanted, version_arch = match.groups()
                if wanted in selected:
                    raise RuntimeError(
                        f"expected exactly one {wanted} RPM in akmods image, "
                        f"found more than one"
                    )
                handle = archive.extractfile(member)
                if handle is None:
                    raise RuntimeError(f"cannot read {member.name} from image")
                data = handle.read()
                if data[:4] != RPM_MAGIC:
                    raise RuntimeError(f"{member.name} is not a raw RPM")
                selected[wanted] = (member.name, version_arch, data)

    missing = [wanted for wanted in WANTED if wanted not in selected]
    if missing:
        raise RuntimeError(f"missing kernel RPMs in akmods image: {missing}")
    versions = {version_arch for _, version_arch, _ in selected.values()}
    if len(versions) != 1:
        raise RuntimeError(f"akmods kernel RPMs have mismatched versions: {sorted(versions)}")

    paths: dict[str, Path] = {}
    for wanted in WANTED:
        _member, version_arch, data = selected[wanted]
        filename = f"{wanted}-{version_arch}.rpm"
        destination = work / filename
        destination.write_bytes(data)
        paths[wanted] = destination
    return paths


def verify_signed_kernel(
    root: Path, config: dict, core_rpm: Path, work: Path
) -> str:
    cert = root / str(config["kernel_signing_cert"])
    expected_cert = str(config["kernel_signing_cert_sha256"]).lower()
    if not cert.is_file():
        raise RuntimeError(f"missing Universal Blue kernel certificate: {cert}")
    if sha256_file(cert) != expected_cert:
        raise RuntimeError("Universal Blue kernel certificate SHA-256 mismatch")

    kver = rpm_field(core_rpm, "%{VERSION}-%{RELEASE}.%{ARCH}")
    module_path = f"./lib/modules/{kver}/vmlinuz"
    script = (
        f"rpm2cpio {shlex.quote(str(core_rpm))} | "
        f"cpio -i --to-stdout --quiet {shlex.quote(module_path)}"
    )
    proc = subprocess.run(["bash", "-lc", script], capture_output=True)
    if proc.returncode != 0 or not proc.stdout:
        detail = proc.stderr.decode("utf-8", "replace").strip()
        raise RuntimeError(f"could not extract vmlinuz from {core_rpm.name}: {detail}")
    vmlinuz = work / "vmlinuz.signed"
    vmlinuz.write_bytes(proc.stdout)

    pem = work / "ublue-kernel-signing.pem"
    run(["openssl", "x509", "-inform", "DER", "-in", str(cert), "-out", str(pem)])
    run(["sbverify", "--cert", str(pem), str(vmlinuz)])
    return kver


def cached_ok(outdir: Path, digest: str, config: dict) -> bool:
    meta_path = outdir / "source.json"
    if not meta_path.is_file():
        return False
    try:
        meta = json.loads(meta_path.read_text(encoding="utf-8"))
    except json.JSONDecodeError:
        return False
    if meta.get("verified_manifest_digest") != digest:
        return False
    if meta.get("kernel_signing_cert_sha256") != config["kernel_signing_cert_sha256"]:
        return False
    if meta.get("cosign_public_key_sha256") != config["cosign_public_key_sha256"]:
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

    config_path = root / "packages/fedora-kwe-remix-ogc-kernel/source.json"
    config = json.loads(config_path.read_text(encoding="utf-8"))
    cache = root / "build/cache"
    outdir = cache / "ogc-rpms"
    outdir.mkdir(parents=True, exist_ok=True)
    work = Path(tempfile.mkdtemp(prefix="ogc-fetch-", dir=str(cache)))
    try:
        cosign = ensure_cosign(root, config)

        public_key = root / str(config["cosign_public_key"])
        expected_pubkey = str(config["cosign_public_key_sha256"]).lower()
        if not public_key.is_file():
            raise RuntimeError(f"missing Universal Blue cosign public key: {public_key}")
        if sha256_file(public_key) != expected_pubkey:
            raise RuntimeError("Universal Blue cosign public key SHA-256 mismatch")

        image = f"{config['repository']}:{config['tag']}"
        print(f"Verifying Universal Blue image {image} ...", flush=True)
        digest = verify_image(image, cosign, public_key)
        print(f"Verified Universal Blue image digest: {digest}", flush=True)

        if cached_ok(outdir, digest, config):
            print("Universal Blue OGC RPM cache already matches verified image", flush=True)
            return 0

        rpms = extract_rpms(image, digest, work / "oci", work)
        kver = verify_signed_kernel(root, config, rpms["kernel-core"], work)

        metadata = {
            "schema": 2,
            "fetched_at": datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
            "source": config["source"],
            "repository": config["repository"],
            "tag": config["tag"],
            "image": image,
            "verified_manifest_digest": digest,
            "cosign_public_key_sha256": expected_pubkey,
            "kernel_signing_cert_sha256": str(config["kernel_signing_cert_sha256"]).lower(),
            "kernel_release": kver,
            "packages": [],
        }
        packages = []
        for wanted in WANTED:
            path = rpms[wanted]
            packages.append({
                "filename": path.name,
                "sha256": sha256_file(path),
                "nevra": rpm_field(path, "%{NAME}-%{VERSION}-%{RELEASE}.%{ARCH}"),
            })
        packages.sort(key=lambda item: item["filename"])
        metadata["packages"] = packages

        for old in outdir.glob("*.rpm"):
            old.unlink()
        for item in packages:
            shutil.copyfile(work / item["filename"], outdir / item["filename"])
        (outdir / "source.json").write_text(
            json.dumps(metadata, indent=2) + "\n", encoding="utf-8"
        )
        print(f"Cached signed OGC RPMs ({kver}) in {outdir.relative_to(root)}", flush=True)
        return 0
    finally:
        shutil.rmtree(work, ignore_errors=True)


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except Exception as exc:  # noqa: BLE001 - CLI error reporting
        print(f"fetch-ogc-rpms: error: {exc}", file=sys.stderr)
        raise SystemExit(1)
