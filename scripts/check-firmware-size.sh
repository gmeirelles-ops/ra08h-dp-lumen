#!/usr/bin/env bash
# CI size gate for release profile (SC-015 / QS-26).
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
ELF="$REPO_ROOT/sdk/ra08h-dp-lumen/out/ra08h-dp-lumen.elf"

TEXT_MAX=30720
BSS_MAX=5120

if [[ ! -f "$ELF" ]]; then
    echo "error: $ELF not found — run release build first" >&2
    exit 1
fi

read -r text data bss dec hex name < <(arm-none-eabi-size "$ELF" | tail -1)

echo "firmware size: text=$text data=$data bss=$bss ($name)"

fail=0
if (( text > TEXT_MAX )); then
    echo "error: text $text exceeds limit $TEXT_MAX" >&2
    fail=1
fi
if (( bss > BSS_MAX )); then
    echo "error: bss $bss exceeds limit $BSS_MAX" >&2
    fail=1
fi

if (( fail != 0 )); then
    exit 1
fi

echo "check-firmware-size: PASS (text<=$TEXT_MAX bss<=$BSS_MAX)"
