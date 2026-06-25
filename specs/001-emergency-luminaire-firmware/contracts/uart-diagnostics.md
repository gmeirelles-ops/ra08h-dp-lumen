# Contract: UART Diagnostics

**Feature**: `001-emergency-luminaire-firmware`  
**Status**: Active (P1+P2+US6)  
**Interface**: J2 programming header — UART TX from module  
**Baud**: 115200 8N1 (default; configurable in platform layer)

## Purpose

Field support reads structured single-line logs without exposing LoRa keys or RF
parameters (constitution IV). Extended fields (`rede_mv`, `bateria_mv`) support bench
calibration (FR-032).

## Log format

One line per state change, debounced button event, voltage change, or periodic
heartbeat (~1 s):

```text
DP-LUMEN modo=<modo> rede=<0|1> bateria=<faixa> carga=<ligada|desligada> led=<rede,bateria,carga> botao=<...> rede_mv=<mV> bateria_mv=<mV>
```

### Field values

| Field | Values |
|---|---|
| `modo` | `rede`, `bateria` |
| `rede` | `0` ausente, `1` presente (filtro IO11 `trilho_mv`, FR-036) |
| `bateria` | `carregada`, `normal`, `baixa`, `critica`, `ausente` |
| `carga` | `ligada`, `desligada` |
| `led` | três chars — `1`/`0` para LEDs rede, bateria, carga |
| `botao` | ver tabela abaixo |
| `rede_mv` | milivolts unsigned no sentido +12V (pós-divisor) |
| `bateria_mv` | milivolts unsigned no sentido bateria (pós-divisor) |

### Coherence rules (FR-031)

- `led` dígito 0 (rede) MUST igualar `rede` (1 → ON, 0 → OFF).
- `led` dígito 1 (bateria) MUST igualar 1 iff `bateria` é `baixa` ou `critica`.
- `led` dígito 2 (carga) MUST igualar 1 iff `bateria=carregada`.
- `carga=ligada` MUST coincidir com saída da lâmpada; triplo `led` MUST coincidir com GPIO.
- Combinações contraditórias são violação de contrato.

### `botao` values

| Value | Meaning |
|---|---|
| `nenhum` | Tick sem atividade de botão |
| `power` | `btn.power` aceito (modo bateria) |
| `teste` | `btn.test` aceito (modo rede) |
| `ignorado:power` | Pressão em modo rede ou faixa crítica |
| `ignorado:teste` | Pressão em modo bateria |

## Examples

```text
DP-LUMEN modo=rede rede=1 bateria=carregada carga=desligada led=101 botao=nenhum rede_mv=12100 bateria_mv=6850
DP-LUMEN modo=rede rede=1 bateria=ausente carga=desligada led=100 botao=nenhum rede_mv=11950 bateria_mv=2100
DP-LUMEN modo=bateria rede=0 bateria=baixa carga=ligada led=010 botao=nenhum rede_mv=0 bateria_mv=5750
DP-LUMEN modo=rede rede=1 bateria=critica carga=desligada led=010 botao=nenhum rede_mv=11200 bateria_mv=5300
```

## Rules

- Emit on: mode change, battery band change, load change, button event, heartbeat.
- First line after boot/reset MUST appear within 2 s when conditions are stable (FR-033).
- MUST NOT log credentials, LoRa keys, DevEUI, or join payloads.
- Rate limit: max 10 lines/s (burst protection).

## Consumer

Human technician via USB-UART adapter on J2 during bench and field diagnosis.

## Implementação

- Módulo: `components/diag/diag_uart.c` (`diag_uart_poll`, `diag_uart_iniciar`)
- Debug de loop: `components/diag/diag_loop.c` — prefixo `DP-LUMEN DBG`
