#!/usr/bin/env python3
"""Parse DP-LUMEN PROFILE UART lines into CSV and markdown device report.

Firmware emits lines like::

  DP-LUMEN PROFILE reason=timer uptime_sec=720 phase=charge phase_sec=720 ...

Use after a bench session (charge and/or discharge) to build documentation tables.

Examples::

  python3 scripts/parse-profile-log.py capture.txt -o report.md --csv profile.csv
  python3 scripts/parse-profile-log.py capture.txt --csv profile.csv
  serial-monitor ... | python3 scripts/parse-profile-log.py - -o report.md
"""
from __future__ import annotations

import argparse
import csv
import re
import statistics
import sys
from collections import defaultdict
from dataclasses import dataclass, fields
from datetime import datetime, timezone
from pathlib import Path
from typing import IO, TextIO

PROFILE_PREFIX = "DP-LUMEN PROFILE"
KV_RE = re.compile(r"(\w+)=([^\s]+)")

SKIP_PREFIXES = ("---", "Monitor:", "DTR/", "RTS/")


@dataclass
class ProfileRow:
    line_no: int
    reason: str
    uptime_sec: int
    phase: str
    phase_sec: int
    mode: str
    mains: int
    batt: str
    load: str
    led: str
    pct: int
    vbat_mv: int
    vbat_raw_mv: int
    mains_mv: int
    vbat_phase_start: int
    vbat_delta: int
    sess_active: int
    sess_dur: int
    slope: int

    @classmethod
    def csv_fieldnames(cls) -> list[str]:
        return [f.name for f in fields(cls)]

    def as_dict(self) -> dict[str, str | int]:
        return {f.name: getattr(self, f.name) for f in fields(self)}


@dataclass
class PhaseSegment:
    phase: str
    start_uptime_sec: int
    end_uptime_sec: int
    start_vbat_mv: int
    end_vbat_mv: int
    min_vbat_mv: int
    max_vbat_mv: int
    samples: int

    @property
    def duration_sec(self) -> int:
        return max(0, self.end_uptime_sec - self.start_uptime_sec)

    @property
    def vbat_delta_mv(self) -> int:
        return self.end_vbat_mv - self.start_vbat_mv


def parse_profile_line(line: str, line_no: int) -> ProfileRow | None:
    if PROFILE_PREFIX not in line:
        return None

    idx = line.find(PROFILE_PREFIX)
    tail = line[idx + len(PROFILE_PREFIX) :].strip()
    kv = dict(KV_RE.findall(tail))
    required = (
        "reason",
        "uptime_sec",
        "phase",
        "phase_sec",
        "mode",
        "mains",
        "batt",
        "load",
        "led",
        "pct",
        "vbat_mv",
        "vbat_raw_mv",
        "mains_mv",
        "vbat_phase_start",
        "vbat_delta",
        "sess_active",
        "sess_dur",
        "slope",
    )
    if not all(k in kv for k in required):
        return None

    return ProfileRow(
        line_no=line_no,
        reason=kv["reason"],
        uptime_sec=int(kv["uptime_sec"]),
        phase=kv["phase"],
        phase_sec=int(kv["phase_sec"]),
        mode=kv["mode"],
        mains=int(kv["mains"]),
        batt=kv["batt"],
        load=kv["load"],
        led=kv["led"],
        pct=int(kv["pct"]),
        vbat_mv=int(kv["vbat_mv"]),
        vbat_raw_mv=int(kv["vbat_raw_mv"]),
        mains_mv=int(kv["mains_mv"]),
        vbat_phase_start=int(kv["vbat_phase_start"]),
        vbat_delta=int(kv["vbat_delta"]),
        sess_active=int(kv["sess_active"]),
        sess_dur=int(kv["sess_dur"]),
        slope=int(kv["slope"]),
    )


def iter_rows(stream: TextIO) -> list[ProfileRow]:
    rows: list[ProfileRow] = []
    for line_no, raw in enumerate(stream, start=1):
        line = raw.strip()
        if not line or line.startswith(SKIP_PREFIXES):
            continue
        row = parse_profile_line(line, line_no)
        if row is not None:
            rows.append(row)
    return rows


def build_phase_segments(rows: list[ProfileRow]) -> list[PhaseSegment]:
    if not rows:
        return []

    runs: list[list[ProfileRow]] = []
    run: list[ProfileRow] = [rows[0]]
    for row in rows[1:]:
        if row.phase == run[0].phase:
            run.append(row)
        else:
            runs.append(run)
            run = [row]
    runs.append(run)

    segments: list[PhaseSegment] = []
    for run_rows in runs:
        vbats = [r.vbat_mv for r in run_rows]
        segments.append(
            PhaseSegment(
                phase=run_rows[0].phase,
                start_uptime_sec=run_rows[0].uptime_sec,
                end_uptime_sec=run_rows[-1].uptime_sec,
                start_vbat_mv=run_rows[0].vbat_mv,
                end_vbat_mv=run_rows[-1].vbat_mv,
                min_vbat_mv=min(vbats),
                max_vbat_mv=max(vbats),
                samples=len(run_rows),
            )
        )
    return segments


def filter_timer_rows(rows: list[ProfileRow]) -> list[ProfileRow]:
    return [r for r in rows if r.reason == "timer"]


def write_csv(path: Path, rows: list[ProfileRow]) -> None:
    with path.open("w", newline="", encoding="utf-8") as fh:
        writer = csv.DictWriter(fh, fieldnames=ProfileRow.csv_fieldnames())
        writer.writeheader()
        for row in rows:
            writer.writerow(row.as_dict())


def _fmt_min(sec: int) -> str:
    return f"{sec // 60} min {sec % 60} s"


def _table(headers: list[str], table_rows: list[list[str]]) -> str:
    if not table_rows:
        return "_Sem dados._\n"
    widths = [len(h) for h in headers]
    for tr in table_rows:
        for i, cell in enumerate(tr):
            widths[i] = max(widths[i], len(cell))
    sep = "|" + "|".join("-" * (w + 2) for w in widths) + "|"
    head = "| " + " | ".join(h.ljust(widths[i]) for i, h in enumerate(headers)) + " |"
    body = "\n".join(
        "| " + " | ".join(c.ljust(widths[i]) for i, c in enumerate(tr)) + " |"
        for tr in table_rows
    )
    return head + "\n" + sep + "\n" + body + "\n"


def render_markdown(
    rows: list[ProfileRow],
    segments: list[PhaseSegment],
    source: str,
    timer_only: bool,
) -> str:
    now = datetime.now(timezone.utc).strftime("%Y-%m-%d %H:%M:%S UTC")
    timer_rows = filter_timer_rows(rows)
    display_rows = timer_rows if timer_only else rows

    uptime_span = 0
    if rows:
        uptime_span = rows[-1].uptime_sec - rows[0].uptime_sec

    charge_segs = [s for s in segments if s.phase == "charge"]
    discharge_segs = [s for s in segments if s.phase == "discharge"]

    pct_by_phase: dict[str, list[int]] = defaultdict(list)
    vbat_by_phase: dict[str, list[int]] = defaultdict(list)
    for row in display_rows:
        pct_by_phase[row.phase].append(row.pct)
        vbat_by_phase[row.phase].append(row.vbat_mv)

    seg_table = [
        [
            s.phase,
            str(s.start_uptime_sec),
            str(s.end_uptime_sec),
            _fmt_min(s.duration_sec),
            str(s.start_vbat_mv),
            str(s.end_vbat_mv),
            f"{s.vbat_delta_mv:+d}",
            str(s.samples),
        ]
        for s in segments
    ]

    timer_table = [
        [
            str(r.uptime_sec),
            _fmt_min(r.uptime_sec),
            r.phase,
            str(r.phase_sec),
            r.batt,
            str(r.pct),
            str(r.vbat_mv),
            str(r.vbat_delta),
            str(r.sess_dur),
            str(r.slope),
        ]
        for r in timer_rows
    ]

    charge_summary = []
    for i, seg in enumerate(charge_segs, start=1):
        charge_summary.append(
            f"- **Carga #{i}**: {_fmt_min(seg.duration_sec)} — "
            f"{seg.start_vbat_mv} mV → {seg.end_vbat_mv} mV "
            f"({seg.vbat_delta_mv:+d} mV), {seg.samples} amostras PROFILE"
        )

    discharge_summary = []
    for i, seg in enumerate(discharge_segs, start=1):
        discharge_summary.append(
            f"- **Descarga #{i}**: {_fmt_min(seg.duration_sec)} — "
            f"{seg.start_vbat_mv} mV → {seg.end_vbat_mv} mV "
            f"({seg.vbat_delta_mv:+d} mV), {seg.samples} amostras PROFILE"
        )

    stats_lines = []
    for phase in ("charge", "discharge", "idle"):
        pcts = pct_by_phase.get(phase, [])
        vbats = vbat_by_phase.get(phase, [])
        if not pcts:
            continue
        stats_lines.append(
            f"| `{phase}` | {len(pcts)} | "
            f"{min(pcts)}–{max(pcts)} % | "
            f"{statistics.mean(pcts):.1f} % | "
            f"{min(vbats)}–{max(vbats)} mV | "
            f"{statistics.mean(vbats):.0f} mV |"
        )

    return f"""# Relatório PROFILE — carga e descarga

**Gerado**: {now}  
**Fonte**: `{source}`  
**Linhas PROFILE**: {len(rows)} (timer: {len(timer_rows)})  
**Uptime coberto**: {_fmt_min(uptime_span)} ({uptime_span} s)

## Resumo executivo

{chr(10).join(charge_summary) if charge_summary else "- Sem fase de carga registrada."}

{chr(10).join(discharge_summary) if discharge_summary else "- Sem fase de descarga registrada."}

## Segmentos de fase

{_table(
    ["Fase", "Início (s)", "Fim (s)", "Duração", "VBAT início", "VBAT fim", "Δ mV", "Amostras"],
    seg_table,
)}

## Estatísticas por fase ({'somente timer' if timer_only else 'todas as linhas'})

| Fase | Amostras | % min–max | % média | VBAT min–max | VBAT média |
|------|----------|-----------|---------|--------------|------------|
{chr(10).join(stats_lines) if stats_lines else "| — | — | — | — | — | — |"}

## Amostras periódicas (reason=timer, ~2 min)

{_table(
    [
        "uptime_s",
        "uptime",
        "phase",
        "phase_s",
        "batt",
        "pct",
        "vbat_mv",
        "vbat_Δ",
        "sess_dur",
        "slope",
    ],
    timer_table,
)}

## Notas

- `phase=charge`: rede presente e modo `mains`.
- `phase=discharge`: modo `battery` com carga (`load=on`).
- `vbat_delta` é relativo ao início da fase atual no firmware.
- Export CSV contém todas as linhas PROFILE (`boot`, `phase`, `timer`).
"""


def run_self_test() -> int:
    sample = (
        "DP-LUMEN PROFILE reason=boot uptime_sec=0 phase=charge phase_sec=0 "
        "mode=mains mains=1 batt=normal load=off led=101 pct=45 "
        "vbat_mv=5980 vbat_raw_mv=5978 mains_mv=11800 vbat_phase_start=5980 "
        "vbat_delta=0 sess_active=0 sess_dur=0 slope=0"
    )
    row = parse_profile_line(sample, 1)
    if row is None or row.phase != "charge" or row.pct != 45:
        print("FAIL parse_profile_line", file=sys.stderr)
        return 1

    rows = [
        row,
        ProfileRow(
            line_no=2,
            reason="timer",
            uptime_sec=120,
            phase="charge",
            phase_sec=120,
            mode="mains",
            mains=1,
            batt="normal",
            load="off",
            led="101",
            pct=52,
            vbat_mv=6100,
            vbat_raw_mv=6098,
            mains_mv=11850,
            vbat_phase_start=5980,
            vbat_delta=120,
            sess_active=0,
            sess_dur=0,
            slope=0,
        ),
        ProfileRow(
            line_no=3,
            reason="phase",
            uptime_sec=300,
            phase="discharge",
            phase_sec=0,
            mode="battery",
            mains=0,
            batt="normal",
            load="on",
            led="011",
            pct=80,
            vbat_mv=6500,
            vbat_raw_mv=6498,
            mains_mv=0,
            vbat_phase_start=6500,
            vbat_delta=0,
            sess_active=1,
            sess_dur=1,
            slope=0,
        ),
    ]
    segments = build_phase_segments(rows)
    if len(segments) != 2 or segments[0].phase != "charge":
        print("FAIL segments", file=sys.stderr)
        return 1

    md = render_markdown(rows, segments, "self-test", timer_only=False)
    if "Carga #1" not in md or "Descarga #1" not in md:
        print("FAIL markdown", file=sys.stderr)
        return 1

    print("OK parse-profile-log self-test")
    return 0


def open_input(path: str) -> IO[str]:
    if path == "-":
        return sys.stdin
    return Path(path).open(encoding="utf-8", errors="replace")


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Convert DP-LUMEN PROFILE UART lines to CSV and markdown report."
    )
    parser.add_argument(
        "log_file",
        nargs="?",
        help="UART capture file, or '-' for stdin",
    )
    parser.add_argument(
        "-o",
        "--output",
        type=Path,
        help="Markdown report path (default: stdout if only --csv, else <log>.profile.md)",
    )
    parser.add_argument(
        "--csv",
        type=Path,
        help="Write all PROFILE rows to CSV",
    )
    parser.add_argument(
        "--timer-only",
        action="store_true",
        help="Markdown stats use only reason=timer rows (~2 min)",
    )
    parser.add_argument("--self-test", action="store_true", help="Run built-in checks")
    args = parser.parse_args()

    if args.self_test:
        return run_self_test()

    if not args.log_file:
        parser.error("log_file is required unless --self-test")

    with open_input(args.log_file) as fh:
        rows = iter_rows(fh)

    if not rows:
        print("error: no DP-LUMEN PROFILE lines found", file=sys.stderr)
        return 1

    segments = build_phase_segments(rows)

    source = args.log_file if args.log_file != "-" else "(stdin)"

    if args.csv:
        write_csv(args.csv, rows)
        print(f"Wrote CSV {args.csv} ({len(rows)} rows)", file=sys.stderr)

    md = render_markdown(rows, segments, source, timer_only=args.timer_only)

    if args.output:
        args.output.write_text(md, encoding="utf-8")
        print(f"Wrote report {args.output}", file=sys.stderr)
    elif args.csv:
        pass
    else:
        default_md = Path(args.log_file).with_suffix(".profile.md") if args.log_file != "-" else Path("profile.report.md")
        default_md.write_text(md, encoding="utf-8")
        print(f"Wrote report {default_md}", file=sys.stderr)

    if not args.output and not args.csv:
        print(md)

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
