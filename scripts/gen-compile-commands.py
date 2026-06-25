#!/usr/bin/env python3
"""Generate compile_commands.json for clangd (RA-08H firmware + host unit tests)."""

from __future__ import annotations

import glob
import json
import os
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SDK = Path(os.environ.get("TREMO_SDK_PATH", "/sdk"))
SDK_PROJECT = ROOT / "sdk" / "ra08h-dp-lumen"
MAKEFILE = SDK_PROJECT / "Makefile"


def parse_continued_assignment(name: str, text: str) -> list[str]:
    pattern = rf"^{re.escape(name)}\s*:=\s*(.*?)(?=^\S|\Z)"
    match = re.search(pattern, text, re.MULTILINE | re.DOTALL)
    if not match:
        return []
    items: list[str] = []
    for raw in match.group(1).replace("\\\n", "\n").split():
        part = raw.strip()
        if part and not part.startswith("#"):
            items.append(part)
    return items


def resolve_source(path: str, makefile_dir: Path) -> Path | None:
    expanded = path.replace("$(TREMO_SDK_PATH)", str(SDK))
    expanded = expanded.replace("$(DP_LUMEN_ROOT)", str(ROOT))
    if "*" in expanded:
        return None
    candidate = (makefile_dir / expanded).resolve()
    if candidate.is_file():
        return candidate
    return None


def expand_wildcards(pattern: str, makefile_dir: Path) -> list[Path]:
    expanded = pattern.replace("$(TREMO_SDK_PATH)", str(SDK))
    expanded = expanded.replace("$(DP_LUMEN_ROOT)", str(ROOT))
    if expanded.startswith("/"):
        base = Path(expanded)
    else:
        base = (makefile_dir / expanded).resolve()
    return sorted(Path(p).resolve() for p in glob.glob(str(base)) if Path(p).is_file())


def firmware_sources(text: str) -> list[Path]:
    makefile_dir = SDK_PROJECT
    sources: list[Path] = []
    seen: set[Path] = set()

    dp_lumen_src = parse_continued_assignment("DP_LUMEN_SRC", text)

    src_match = re.search(
        r"\$\(PROJECT\)_SOURCE\s*:=\s*(.*?)(?=^\$\(PROJECT\)_INC_PATH)",
        text,
        re.MULTILINE | re.DOTALL,
    )
    if not src_match:
        print("error: could not parse $(PROJECT)_SOURCE from Makefile", file=sys.stderr)
        sys.exit(1)

    tokens: list[str] = []
    for raw in src_match.group(1).replace("\\\n", "\n").split():
        token = raw.strip()
        if not token or token.startswith("#"):
            continue
        if token == "$(DP_LUMEN_SRC)":
            tokens.extend(dp_lumen_src)
        else:
            tokens.append(token)

    for token in tokens:
        if "*" in token:
            for path in expand_wildcards(token, makefile_dir):
                if path.suffix in (".c", ".cpp") and path not in seen:
                    seen.add(path)
                    sources.append(path)
        else:
            path = resolve_source(token, makefile_dir)
            if path is not None and path.suffix in (".c", ".cpp") and path not in seen:
                seen.add(path)
                sources.append(path)

    return sources


def firmware_includes(text: str) -> list[str]:
    makefile_dir = SDK_PROJECT
    inc_match = re.search(
        r"\$\(PROJECT\)_INC_PATH\s*:=\s*(.*?)(?=^\$\(PROJECT\)_CFLAGS)",
        text,
        re.MULTILINE | re.DOTALL,
    )
    if not inc_match:
        return []

    flags: list[str] = []
    for raw in inc_match.group(1).replace("\\\n", "\n").split():
        token = raw.strip()
        if not token:
            continue
        expanded = token.replace("$(TREMO_SDK_PATH)", str(SDK))
        expanded = expanded.replace("$(DP_LUMEN_ROOT)", str(ROOT))
        path = (makefile_dir / expanded).resolve() if not expanded.startswith("/") else Path(expanded)
        if path.is_dir():
            flags.append(f"-I{path}")
    return flags


def firmware_defines(text: str) -> list[str]:
    match = re.search(r"\$\(PROJECT\)_DEFINES\s*:=\s*(.+)", text)
    if not match:
        return []
    return match.group(1).strip().split()


def firmware_cflags(text: str) -> list[str]:
    match = re.search(r"\$\(PROJECT\)_CFLAGS\s*:=\s*(.+)", text)
    if not match:
        return []
    return match.group(1).strip().split()


def make_entry(
    compiler: str,
    source: Path,
    work_dir: Path,
    includes: list[str],
    defines: list[str],
    extra: list[str],
) -> dict:
    args = [compiler, "-c", *extra, *includes, *defines, str(source)]
    return {
        "directory": str(work_dir),
        "file": str(source),
        "command": " ".join(args),
    }


def host_test_entries() -> list[dict]:
    domain = ROOT / "components" / "domain"
    drivers = ROOT / "components" / "drivers"
    platform = ROOT / "components" / "platform" / "ra08h"
    protocol = ROOT / "components" / "protocol"
    tests = ROOT / "tests" / "unit"
    work = ROOT / "build" / "clangd-host"

    includes = [
        f"-I{drivers}",
        f"-I{domain}",
        f"-I{platform}",
        f"-I{protocol}",
    ]
    defines = ["-DDP_LUMEN_PLATFORM_STUB=1"]
    extra = ["-std=c11", "-Wall"]

    entries: list[dict] = []

    test_sources = sorted(tests.glob("test_*.c"))
    for test in test_sources:
        entries.append(make_entry("gcc", test, work, includes, defines, extra))

    support_sources = [
        domain / "battery_band.c",
        domain / "button_policy.c",
        domain / "luminaire_sm.c",
        domain / "telemetry.c",
        protocol / "telemetry_codec.c",
        drivers / "board_gpio.c",
        platform / "platform_tick.c",
    ]
    for src in support_sources:
        if src.is_file():
            entries.append(make_entry("gcc", src, work, includes, defines, extra))

    return entries


def main() -> int:
    if not MAKEFILE.is_file():
        print(f"error: missing {MAKEFILE}", file=sys.stderr)
        return 1
    if not SDK.is_dir():
        print(f"warning: SDK not found at {SDK} — include paths may be incomplete", file=sys.stderr)

    text = MAKEFILE.read_text(encoding="utf-8")
    sources = firmware_sources(text)
    includes = firmware_includes(text)
    defines = firmware_defines(text)
    cflags = firmware_cflags(text)

    fw_extra = [
        "-mcpu=cortex-m4",
        "-mthumb",
        "-ffunction-sections",
        "-mfpu=fpv4-sp-d16",
        "-mfloat-abi=softfp",
        *cflags,
    ]

    entries: list[dict] = []
    work_dir = SDK_PROJECT
    for src in sources:
        entries.append(
            make_entry(
                "arm-none-eabi-gcc",
                src,
                work_dir,
                includes,
                defines,
                fw_extra,
            )
        )

    entries.extend(host_test_entries())

    out = ROOT / "compile_commands.json"
    out.write_text(json.dumps(entries, indent=2) + "\n", encoding="utf-8")
    print(f"Wrote {len(entries)} compile commands to {out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
