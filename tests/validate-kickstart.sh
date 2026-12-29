#!/bin/bash
# Quick kickstart-only lint (can run in devbox; no ISO build needed).
set -euo pipefail

if [ ! -e /run/.containerenv ] || [ ! -e /etc/fedora-kwe-remix-devbox ]; then
    echo "ERROR: run inside the devbox distrobox." >&2
    exit 1
fi

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
KS="$ROOT/kickstart/fedora-kwe-remix.ks"

ksvalidator "$KS"
[ -f "$ROOT/tests/vm-automated.ks" ] && ksvalidator "$ROOT/tests/vm-automated.ks"

# Storage / user / account / locale spokes must stay manual in the shipped ISO.
if grep -Eq '^[[:space:]]*(part|partition|autopart|clearpart|ignoredisk|bootloader|user|rootpw|network|lang|keyboard|timezone|services|xconfig|text|reboot|poweroff|halt)[[:space:]]' "$KS"; then
    echo "FAIL: shipped kickstart contains a command that disables an interactive Everything spoke." >&2
    exit 1
fi

grep -q '^weecrag-kwe-welcome$' "$KS" || { echo "FAIL: KWE Welcome missing from kickstart packages" >&2; exit 1; }
grep -q '^git$' "$KS" || { echo "FAIL: git missing from kickstart packages" >&2; exit 1; }
grep -q '^git$' "$ROOT/tests/vm-automated.ks" || { echo "FAIL: git missing from test kickstart packages" >&2; exit 1; }
grep -q '^minisign$' "$KS" || { echo "FAIL: minisign missing from kickstart packages" >&2; exit 1; }
grep -q '^minisign$' "$ROOT/tests/vm-automated.ks" || { echo "FAIL: minisign missing from test kickstart packages" >&2; exit 1; }
if grep -q '^lgl-system-loadout$' "$KS"; then
    echo "FAIL: lgl-system-loadout must not be preinstalled" >&2
    exit 1
fi
grep -q '/usr/bin/remixctl lock' "$KS" || { echo "FAIL: remixctl lock missing from kickstart %post" >&2; exit 1; }

echo "Kickstart lint passed: interactive Everything spokes preserved."
