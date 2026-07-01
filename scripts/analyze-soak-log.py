#!/usr/bin/env python3
"""Analyze dp-lumen UART soak log and write markdown summary."""
from __future__ import annotations

import argparse
import re
import statistics
import sys
from collections import Counter
from datetime import datetime, timezone
from pathlib import Path

BATTERY_MV_CHARGED = 6700
BATTERY_MV_CRITICAL = 3800
BATTERY_MV_ABSENT_MIN = 3500
BATTERY_MV_ABSENT_MAX = 8500
BATTERY_MV_COUPLED_ABSENT_MIN = 6000
BATTERY_MV_COUPLED_ABSENT_HIGH_MAX = BATTERY_MV_CHARGED - 1

MODE_RE = re.compile(
    r"DP-LUMEN mode=(?P<mode>\w+) mains=(?P<mains>[01]) batt=(?P<batt>\w+) "
    r"load=(?P<load>\w+) .*? mains_mv=(?P<mains_mv>\d+) vbat_mv=(?P<vbat_mv>\d+)"
    r"(?: health=(?P<health>\w+) soh=(?P<soh>\d+) t_low=(?P<t_low>\d+) slope=(?P<slope>-?\d+))?"
)
BOOT_RE = re.compile(r"DP-LUMEN BOOT.*reset_reason=(?P<reason>\w+)")
DBG_RE = re.compile(
    r"DP-LUMEN DBG reason=heartbeat tick=(?P<tick>\d+).*?"
    r"mains=(?P<mains>[01]) mains_mv=(?P<mains_mv>\d+) vbat_mv=(?P<vbat_mv>\d+) "
    r"lora_busy=(?P<lora_busy>[01])"
)


def battery_pct_classify(battery_mv: int, mains_present: bool) -> int:
    if battery_mv < BATTERY_MV_ABSENT_MIN or battery_mv > BATTERY_MV_ABSENT_MAX:
        return 0
    if mains_present and (
        BATTERY_MV_COUPLED_ABSENT_MIN <= battery_mv <= BATTERY_MV_COUPLED_ABSENT_HIGH_MAX
    ):
        return 0
    if battery_mv <= BATTERY_MV_CRITICAL:
        return 0
    if battery_mv >= BATTERY_MV_CHARGED:
        return 100
    span = BATTERY_MV_CHARGED - BATTERY_MV_CRITICAL
    return int(((battery_mv - BATTERY_MV_CRITICAL) * 100) // span)


def parse_log(path: Path) -> dict:
    lines = path.read_text(errors="replace").splitlines()
    mode_lines: list[dict] = []
    dbg_ticks: list[int] = []
    boot_events: list[str] = []
    lora_busy_samples = 0
    gap_warnings: list[str] = []

    prev_tick: int | None = None
    for raw in lines:
        if raw.startswith("---") or raw.startswith("Monitor:") or raw.startswith("DTR/"):
            continue
        boot = BOOT_RE.search(raw)
        if boot:
            boot_events.append(boot.group("reason"))
            continue
        m = MODE_RE.search(raw)
        if m:
            mains = m.group("mains") == "1"
            vbat = int(m.group("vbat_mv"))
            mode_lines.append(
                {
                    "mode": m.group("mode"),
                    "mains": mains,
                    "batt": m.group("batt"),
                    "load": m.group("load"),
                    "mains_mv": int(m.group("mains_mv")),
                    "vbat_mv": vbat,
                    "pct": battery_pct_classify(vbat, mains),
                    "health": m.group("health"),
                    "soh": int(m.group("soh")) if m.group("soh") else None,
                }
            )
            continue
        d = DBG_RE.search(raw)
        if d:
            tick = int(d.group("tick"))
            if prev_tick is not None and tick < prev_tick - 1000:
                gap_warnings.append(f"tick drop {prev_tick} -> {tick} (likely reset)")
            prev_tick = tick
            dbg_ticks.append(tick)
            if d.group("lora_busy") == "1":
                lora_busy_samples += 1

    pcts = [r["pct"] for r in mode_lines]
    vbats = [r["vbat_mv"] for r in mode_lines]
    batt_counter = Counter(r["batt"] for r in mode_lines)
    mode_counter = Counter(r["mode"] for r in mode_lines)
    load_on = sum(1 for r in mode_lines if r["load"] == "on")

    uptime_min = 0.0
    if dbg_ticks:
        uptime_min = max(dbg_ticks) / 20.0 / 60.0

    return {
        "path": str(path),
        "total_lines": len(lines),
        "dp_mode_lines": len(mode_lines),
        "dp_dbg_lines": len(dbg_ticks),
        "boot_events": boot_events,
        "unplanned_resets": sum(
            1 for r in boot_events if r not in ("power_on", "pin", "software")
        ),
        "tick_drops": gap_warnings,
        "lora_busy_samples": lora_busy_samples,
        "uptime_min": uptime_min,
        "pct_min": min(pcts) if pcts else None,
        "pct_max": max(pcts) if pcts else None,
        "pct_mean": statistics.mean(pcts) if pcts else None,
        "pct_median": statistics.median(pcts) if pcts else None,
        "pct_stdev": statistics.pstdev(pcts) if len(pcts) > 1 else 0.0,
        "vbat_min": min(vbats) if vbats else None,
        "vbat_max": max(vbats) if vbats else None,
        "vbat_mean": statistics.mean(vbats) if vbats else None,
        "batt_counter": batt_counter,
        "mode_counter": mode_counter,
        "load_on_samples": load_on,
        "health_values": Counter(
            r["health"] for r in mode_lines if r.get("health")
        ),
        "soh_values": [r["soh"] for r in mode_lines if r.get("soh") is not None],
    }


def render_summary(data: dict, started: str, ended: str, duration_target_min: int) -> str:
    boot_list = data["boot_events"] or ["(nenhum capturado)"]
    tick_drops = data["tick_drops"] or ["(nenhum)"]
    batt_rows = "\n".join(
        f"| `{band}` | {count} |" for band, count in sorted(data["batt_counter"].items())
    )
    mode_rows = "\n".join(
        f"| `{mode}` | {count} |" for mode, count in sorted(data["mode_counter"].items())
    )
    health_rows = (
        "\n".join(
            f"| `{h}` | {c} |" for h, c in sorted(data["health_values"].items())
        )
        if data["health_values"]
        else "| — | — |"
    )

    soh_known = [s for s in data["soh_values"] if s != 255]
    soh_line = (
        f"min={min(soh_known)} max={max(soh_known)} média={statistics.mean(soh_known):.1f}"
        if soh_known
        else "sem SOH válido (255/unknown)"
    )

    return f"""# Soak UART — resumo 1 h

**Gerado**: {ended} UTC  
**Log**: `{data["path"]}`  
**Janela**: {started} → {ended} (alvo {duration_target_min} min)

## Resets

| Métrica | Valor |
|---|---|
| Linhas `DP-LUMEN BOOT` | {len(data["boot_events"])} |
| Motivos | {", ".join(boot_list)} |
| Resets não planejados (`iwdg`/`bor`/`wdg`) | {data["unplanned_resets"]} |
| Quedas de `tick` (reset inferido) | {len(data["tick_drops"])} |

Detalhe quedas de tick:
{chr(10).join(f"- {x}" for x in tick_drops)}

## Bateria (`vbat_mv` → % telemetria)

Fórmula firmware: linear 5,4 V → 0 %, 6,7 V → 100 % (`battery_pct_classify`).

| Métrica | Valor |
|---|---|
| Amostras `mode=` | {data["dp_mode_lines"]} |
| **% mín** | {data["pct_min"]} % |
| **% máx** | {data["pct_max"]} % |
| **% média** | {data["pct_mean"]:.1f} % |
| **% mediana** | {data["pct_median"]:.1f} % |
| Desvio padrão % | {data["pct_stdev"]:.2f} |
| `vbat_mv` min / max / média | {data["vbat_min"]} / {data["vbat_max"]} / {data["vbat_mean"]:.0f} mV |

### Faixa `batt=` (UART)

| Faixa | Ocorrências |
|---|---|
{batt_rows or "| — | — |"}

### Saúde descarga

| `health` | Ocorrências |
|---|---|
{health_rows}

SOH: {soh_line}

## Operação

| Métrica | Valor |
|---|---|
| Uptime máx (`tick`/20/60) | {data["uptime_min"]:.1f} min |
| Heartbeats DBG | {data["dp_dbg_lines"]} |
| `lora_busy=1` | {data["lora_busy_samples"]} |
| Amostras `load=on` | {data["load_on_samples"]} |

### Modo

| Modo | Ocorrências |
|---|---|
{mode_rows or "| — | — |"}

## Critério QS-25 (30 min soak)

- Zero `reset_reason=iwdg`/`bor`: **{"PASS" if data["unplanned_resets"] == 0 and not any("iwdg" in b or "bor" in b for b in data["boot_events"]) else "FAIL"}**
- Heartbeat contínuo: **{"PASS" if data["dp_dbg_lines"] >= duration_target_min * 30 else "CHECK"}** ({data["dp_dbg_lines"]} heartbeats; esperado ~≥{duration_target_min * 30})
"""


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("log_file", type=Path)
    parser.add_argument("-o", "--output", type=Path, required=True)
    parser.add_argument("--started", default="")
    parser.add_argument("--duration-min", type=int, default=60)
    args = parser.parse_args()

    if not args.log_file.is_file():
        print(f"error: missing log {args.log_file}", file=sys.stderr)
        return 1

    data = parse_log(args.log_file)
    ended = datetime.now(timezone.utc).strftime("%Y-%m-%d %H:%M:%S")
    started = args.started or "(não registrado)"
    summary = render_summary(data, started, ended, args.duration_min)
    args.output.write_text(summary, encoding="utf-8")
    print(f"Wrote {args.output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
