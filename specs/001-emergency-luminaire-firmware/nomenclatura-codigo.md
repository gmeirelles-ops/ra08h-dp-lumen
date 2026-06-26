# Nomenclatura do código

**Data**: 2026-06-25 (atualizado Phase 14)  
**Feature**: `001-emergency-luminaire-firmware`

## Política vigente (Phase 14)

O código-fonte C usa **identificadores em inglês** (funções, tipos, enums, structs).
Strings UART de produto também em inglês — ver
[contracts/uart-diagnostics.md](./contracts/uart-diagnostics.md).

A tabela abaixo documenta o rename PT **planejado mas não executado**. Não aplicar
rename sem nova decisão de produto e tarefa Spec Kit dedicada.

## Arquivos (planejado PT → atual EN)

| Antes (inglês) | Atual (português) |
|---|---|
| `luminaire_sm.c` / `.h` | `sm_luminaria.c` / `.h` |
| `battery_band.c` / `.h` | `faixa_bateria.c` / `.h` |
| `button_policy.c` / `.h` | `politica_botao.c` / `.h` |
| `telemetry.c` / `.h` | `telemetria.c` / `.h` |
| `telemetry_codec.c` / `.h` | `codec_telemetria.c` / `.h` |
| `board_adc.c` / `.h` | `placa_adc.c` / `.h` |
| `board_gpio.c` / `.h` | `placa_gpio.c` / `.h` |
| `board_pins.h` | `pinos_placa.h` |
| `debounce.c` / `.h` | `antirruido.c` / `.h` |
| `lora_radio.c` / `.h` | `radio_lora.c` / `.h` |
| `uart_diag.c` / `.h` | `diag_uart.c` / `.h` |
| `loop_diag.c` / `.h` | `diag_loop.c` / `.h` |
| `platform_init.c` / `.h` | `plataforma_init.c` / `.h` |
| `platform_tick.c` / `.h` | `plataforma_tick.c` / `.h` |
| `platform_uart.c` / `.h` | `plataforma_uart.c` / `.h` |

## Testes unitários (host)

| Antes | Atual |
|---|---|
| `test_battery_band.c` | `test_faixa_bateria.c` |
| `test_button_policy.c` | `test_politica_botao.c` |
| `test_luminaire_sm.c` | `test_sm_luminaria.c` |
| `test_telemetry_codec.c` | `test_codec_telemetria.c` |
| `test_board_adc_mains_filter.c` | `test_placa_adc_filtro_rede.c` |

## API pública (domínio)

| Antes | Atual |
|---|---|
| `luminaire_sm_init()` | `sm_luminaria_iniciar()` |
| `luminaire_sm_tick()` | `sm_luminaria_atualizar()` |
| `luminaire_sm_apply_outputs()` | `sm_luminaria_aplicar_saidas()` |
| `luminaire_state_t` | `estado_luminaria_t` |
| `luminaire_inputs_t` | `entradas_luminaria_t` |
| `OPERATING_MODE_AC_ACTIVE` | `MODO_OPERACAO_REDE_ATIVA` |
| `OPERATING_MODE_BATTERY_EMERGENCY` | `MODO_OPERACAO_EMERGENCIA_BATERIA` |
| `battery_band_from_mv()` | `faixa_bateria_de_mv()` |
| `battery_pct_from_mv()` | `pct_bateria_de_mv()` |
| `button_policy_eval()` | `politica_botao_avaliar()` |
| `telemetry_snapshot_build()` | `telemetria_montar_instantaneo()` |
| `telemetry_encode()` | `telemetria_codificar()` |
| `checksum_calc()` | `checksum_calcular()` |
| `crypt()` | `criptografar_bytes()` |

## Drivers e conectividade

| Antes | Atual |
|---|---|
| `board_adc_sample()` | `placa_adc_amostrar()` |
| `board_adc_force_mains_poll()` | `placa_adc_forcar_poll_rede()` |
| `debounce_tick()` | `antirruido_tick()` |
| `debounce_is_pressed()` | `antirruido_pressionado()` |
| `lora_radio_init()` / `send()` / `process()` / `busy()` | `radio_lora_iniciar()` / `enviar()` / `processar()` / `ocupado()` |
| `platform_tick_wait()` | `plataforma_tick_aguardar()` |
| `platform_millis()` | `plataforma_milissegundos()` |

## Diagnóstico UART

Formato atual (ver [contracts/uart-diagnostics.md](./contracts/uart-diagnostics.md)):

```text
DP-LUMEN modo=<rede|bateria> rede=<0|1> bateria=<faixa> carga=<ligada|desligada> led=<SBL> botao=<...> rede_mv=<mV> bateria_mv=<mV>
```

## O que permanece em inglês

- `lora_config.h` — macros do SDK Tremo (`CONFIG_LORA_*`)
- APIs do driver SX126x (`Radio.Init`, `Radio.Send`, …)
- Payload LoRa no ar — **inalterado** (compatível com `ra08h-dp-comm`)
