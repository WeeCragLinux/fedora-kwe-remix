#!/bin/bash
# Host-side wrapper: every build step runs inside the devbox distrobox.
# Usage: ./build.sh [setup|fetch|rpms|iso|validate|manifest|all|clean|help]
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DEVBOX="${DEVBOX:-devbox}"
command -v distrobox >/dev/null 2>&1 || { echo "ERROR: distrobox is required on the host" >&2; exit 1; }

run_in_devbox() {
    distrobox enter "$DEVBOX" -- bash "$ROOT/scripts/$1"
}

case "${1:-help}" in
    setup)
        distrobox enter "$DEVBOX" -- sudo bash "$ROOT/scripts/devbox-setup.sh"
        ;;
    fetch)
        run_in_devbox fetch-inputs.sh
        ;;
    rpms)
        run_in_devbox build-rpms.sh
        run_in_devbox build-ogc-rpms.sh
        ;;
    iso)
        run_in_devbox build-iso.sh
        ;;
    validate)
        run_in_devbox validate.sh
        ;;
    manifest)
        run_in_devbox write-manifest.sh
        ;;
    all)
        run_in_devbox fetch-inputs.sh
        run_in_devbox build-iso.sh
        run_in_devbox validate.sh
        ;;
    clean)
        rm -rf "$ROOT/build/rpmbuild" "$ROOT/build/iso" "$ROOT/out/iso"
        ;;
    help|-h|--help)
        cat <<'EOF'
Fedora KWE Remix build wrapper (runs builds inside the devbox distrobox):
  ./build.sh setup      one-time devbox tooling + COPR repos
  ./build.sh fetch      fetch/verify Fedora Everything ISO + COPR RPMs + cosign
  ./build.sh rpms       build the four remix RPMs
  ./build.sh iso        build out/iso/fedora-kwe-remix-45-x86_64.iso
  ./build.sh validate   validate kickstart, RPMs, ISO contents, EFI, md5
  ./build.sh manifest   write manifests/fedora-kwe-remix.lock (needs network)
  ./build.sh all        fetch + iso + validate
  ./build.sh clean      remove build outputs (keeps build/cache)
EOF
        ;;
    *)
        echo "Unknown command: $1" >&2
        exit 2
        ;;
esac
