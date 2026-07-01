#!/usr/bin/env bash
# Status-bar actions: build, clean, flash, monitor (RA-08H / Tremo SDK).
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
PROJECT_DIR="$REPO_ROOT/sdk/ra08h-dp-lumen"

# Porta padrão do conversor J2 (flash @ 921600, monitor @ 115200).
DEFAULT_SERIAL_PORT="${DEFAULT_SERIAL_PORT:-/dev/ttyUSB0}"

detect_serial_port() {
    local preferred="${SERIAL_PORT:-$DEFAULT_SERIAL_PORT}"

    if [[ -e "$preferred" ]]; then
        echo "$preferred"
        return
    fi

    if [[ -n "${SERIAL_PORT:-}" ]]; then
        echo "warn: SERIAL_PORT=$SERIAL_PORT não existe; tentando auto-detecção..." >&2
    elif [[ "$preferred" != "$DEFAULT_SERIAL_PORT" ]] || [[ ! -e "$DEFAULT_SERIAL_PORT" ]]; then
        echo "warn: $DEFAULT_SERIAL_PORT não encontrada; tentando auto-detecção..." >&2
    fi

    local -a candidates=()
    shopt -s nullglob
    candidates=(/dev/ttyUSB* /dev/ttyACM*)
    shopt -u nullglob

    if ((${#candidates[@]} > 0)); then
        echo "${candidates[0]}"
        return
    fi

    echo "$preferred"
}

list_serial_ports() {
    shopt -s nullglob
    local ports=(/dev/ttyACM* /dev/ttyUSB*)
    shopt -u nullglob
    if ((${#ports[@]} == 0)); then
        echo "(nenhuma — plugue o conversor USB-serial)"
    else
        printf '%s\n' "${ports[@]}"
    fi
}

require_serial_port() {
    local port="$1"
    if [[ ! -e "$port" ]]; then
        echo "error: porta $port não encontrada." >&2
        echo "Portas disponíveis:" >&2
        list_serial_ports >&2
        echo "Defina manualmente, ex.: export SERIAL_PORT=/dev/ttyUSB1" >&2
        exit 1
    fi
}

ensure_tremo_loader_patched() {
    local loader="${TREMO_LOADER_PATH:-/sdk/build/scripts/tremo_loader.py}"
    if [[ -f "$loader" ]]; then
        python3 "${SCRIPT_DIR}/patch-tremo-loader-exit.py" "$loader"
    fi
}

post_flash_run() {
    local port="$1"
    SERIAL_PORT="$port" python3 "${SCRIPT_DIR}/post-flash-run.py" -p "$port"
}

flash_firmware() {
    local port="$1"
    local log
    log="$(mktemp)"
    trap 'rm -f "$log"' RETURN

    if ! make -C "$PROJECT_DIR" SERIAL_PORT="$port" flash 2>&1 | tee "$log"; then
        echo "error: make flash failed" >&2
        return 1
    fi
    if ! grep -q "Download files successfully" "$log"; then
        echo "error: flash não concluiu — placa em modo BOOT? Feche o Monitor." >&2
        echo "  Dica: DTR→BOOT, RTS→RST ou boot manual (pin 7→1, pulse 6)" >&2
        return 1
    fi
    post_flash_run "$port"
}

usage() {
    echo "usage: $0 build|clean|flash|monitor" >&2
    exit 1
}

[[ $# -eq 1 ]] || usage

case "$1" in
    build)
        make -C "$PROJECT_DIR" -j"$(nproc)" DP_LUMEN_BUILD_PROFILE="${DP_LUMEN_BUILD_PROFILE:-release}"
        ;;
    clean)
        make -C "$PROJECT_DIR" clean
        ;;
    flash)
        port="$(detect_serial_port)"
        echo "Using serial port: $port"
        require_serial_port "$port"
        if command -v fuser >/dev/null 2>&1 && fuser "$port" >/dev/null 2>&1; then
            echo "error: $port busy — close serial monitor before flashing." >&2
            exit 1
        fi
        ensure_tremo_loader_patched
        echo "Building firmware before flash…"
        make -C "$PROJECT_DIR" -j"$(nproc)" DP_LUMEN_BUILD_PROFILE="${DP_LUMEN_BUILD_PROFILE:-release}"
        flash_firmware "$port"
        ;;
    monitor)
        port="$(detect_serial_port)"
        require_serial_port "$port"
        echo "Opening monitor on $port @ 115200 (UART diag J2). Ctrl+C to exit."
        exec python3 "${SCRIPT_DIR}/serial-monitor.py" -p "$port" -b 115200
        ;;
    *)
        usage
        ;;
esac
