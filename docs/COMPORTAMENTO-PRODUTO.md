# dp-lumen — Comportamento do firmware (produção)

Documento de referência para engenharia: luminária de emergência Diponto com módulo **RA-08H** (MCU ASR6601), bateria **UP645 6V** e telemetria **LoRa P2P**.

**Versão do firmware**: branch `main` (pós spec 003)  
**Hardware**: `hw-dp-lumen/04. Projeto` v0.0.1  
**Perfil de build padrão**: `release` (UART silenciosa)

---

## 1. Visão geral

O firmware controla:

- Detecção de rede elétrica (AC) e modo emergência por bateria
- Acionamento das lâmpadas LED1/LED2 via MOSFET
- Três LEDs de status na placa
- Leitura de tensão da bateria e da rede
- Telemetria LoRa para gateway `ra08h-dp-comm`
- Proteção contra descarga profunda da bateria

O carregador da bateria é **analógico** (LM317 + VIPer22). O firmware **não** controla carga.

Loop principal cooperativo a cada **50 ms** (sem RTOS na aplicação).

---

## 2. Mapa de hardware (GPIO)

| Função | Pino RA-08H | Uso |
|--------|-------------|-----|
| `ADC_IN1` / VBAT | IO8 | Tensão da bateria J3 (amostrada a cada 50 ms) |
| `ADC_IN0` / +12V | IO11 | Detecção de rede (amostrada até 1×/s + poll imediato na queda) |
| `btn.test` | IO9 | Teste momentâneo (active-low, pull-up) |
| `btn.power` | IO15 | Liga/desliga carga em emergência (active-low) |
| `LED.STATUS` (azul) | IO4 | Rede presente |
| `LED.BATTERY` (vermelho) | IO5 | Indicador de bateria / emergência |
| `LED.LOAD` (verde) | IO7 | Carga / bateria carregada |
| `SPOTLIGHT.EN` | IO14 | Habilita LED1 + LED2 |

Conector de diagnóstico **J2**: UART 115200 8N1 (usado apenas em perfil `bench`).

---

## 3. Modos operacionais

### 3.1 Modo rede (`mode=mains`, `AC_ACTIVE`)

**Condição**: tensão no trilho +12V (IO11) ≥ **10,0 V** (entra); ≤ **9,0 V** (sai).

| Item | Comportamento |
|------|----------------|
| Lâmpadas | **OFF** por padrão |
| `btn.test` | Liga lâmpadas **enquanto pressionado**; soltar → OFF |
| `btn.power` | **Ignorado** |
| LED azul (status) | **ON** |
| LED vermelho | ON somente se `batt=low` ou `batt=critical` (≤ 4,0 V) |
| LED verde | ON enquanto bateria **não** está `charged` (proxy de “carregando”) |
| LoRa | Byte 3 = `mains_rail` (codificação do trilho +12V) |

### 3.2 Modo bateria (`mode=battery`, `BATTERY_EMERGENCY`)

**Condição**: rede ausente (IO11 abaixo do limiar de saída).

| Item | Comportamento |
|------|----------------|
| Entrada no modo | Automática na queda de rede |
| Lâmpadas | Ligam **automaticamente** ao entrar (exceto ver §3.3) |
| `btn.power` | **Alterna** lâmpadas ON/OFF |
| `btn.test` | **Ignorado** |
| LED azul | **OFF** |
| LED vermelho | **ON** em todo modo bateria, exceto `batt=absent` |
| LED verde | ON quando bateria `charged` (≥ 6,7 V) |
| LoRa | Byte 3 = `vbat_encoded` (tensão codificada) |

### 3.3 Exceções na transição para emergência

| Situação | Lâmpadas ao perder rede |
|----------|-------------------------|
| `btn.test` pressionado no instante da queda | **OFF** (fim do teste momentâneo) |
| `batt=critical` ou `batt=absent` | **OFF** |
| Primeiros **5 s** após reset (boot grace) | **OFF**; após grace, auto-liga se bateria OK |

### 3.4 Retorno da rede

Ao voltar AC: modo rede, lâmpadas **OFF**, regras de `btn.test` voltam a valer.

---

## 4. Faixas de bateria (UP645 6V)

Tensão medida em **mV filtrados** no ADC IO8. Histerese evita oscilação entre faixas.

| Faixa UART `batt=` | Entrada (mV) | Saída (histerese) |
|--------------------|--------------|-------------------|
| `charged` | ≥ 6700 | sai se < 6600 |
| `normal` | entre charged exit e low | — |
| `low` | ≤ 4000 | sai se > 4300 |
| `critical` | ≤ 3800 | sai se > 4100 |
| `absent` | < 3500 ou > 8500 | — |

**Fantasma com rede (J3 aberto)**: com `mains=1`, VBAT entre 6000–6699 mV → `absent` (acoplamento do carregador).

**Percentual telemetria** (byte 2 LoRa):

```text
battery_pct = clamp((vbat_mv - 3800) * 100 / (6700 - 3800), 0, 100)
```

---

## 5. LEDs — resumo visual

| LED | Cor | Modo rede | Modo bateria |
|-----|-----|-----------|--------------|
| Status (IO4) | Azul | ON | OFF |
| Bateria (IO5) | Vermelho | ON se `low` ou `critical` | **ON** (exceto `absent`) |
| Carga (IO7) | Verde | ON se não `charged` | ON se `charged` |

**Exemplos de triplo `led=` (status·bateria·carga):**

| Situação | `led=` |
|----------|--------|
| Rede, bateria normal carregando | `101` |
| Rede, bateria carregada | `100` |
| Bateria, tensão normal, emergência | `010` |
| Bateria, pack carregado | `011` |
| Bateria, faixa crítica | `010` |

---

## 6. Botões

| Botão | Modo rede | Modo bateria |
|-------|-----------|--------------|
| **Test** (IO9) | Lâmpadas ON enquanto segurar | Ignorado |
| **Power** (IO15) | Ignorado | Toggle lâmpadas ON/OFF |

**Debounce**: 50 ms (1 tick).

**Proteção crítica**: em `batt=critical`, `btn.power` **não** liga a carga. Se a carga já estava ON, o firmware força OFF após **2 s** estáveis em crítico (evita queda transitória do ADC).

---

## 7. Telemetria LoRa

### 7.1 Parâmetros RF

| Parâmetro | Valor |
|-----------|-------|
| Frequência | **923,5 MHz** |
| SF / BW / CR | SF7, BW 500 kHz, CR 4/5 |
| Potência TX | 14 dBm (firmware; contrato documenta 22 dBm para revisão futura) |
| Direção | **Somente uplink** (sem downlink) |

### 7.2 Frame (4 bytes aplicação + checksum)

| Byte | Conteúdo |
|------|----------|
| 0 | Checksum dos bytes 1–3 |
| 1 | `product_id = 4` |
| 2 | `status_flags` (bits de rede, carga, LEDs, modo bateria, fim de sessão) |
| 3 | `battery_pct` (0–100) |
| 4 | `mains_rail` **ou** `vbat_encoded` conforme modo |

Frame final: `crypt()` (NOT bitwise) — igual ao gateway `ra08h-dp-comm`.

### 7.3 Codificação byte 3 (LoRa v1.4)

**Modo rede:**

```text
mains_rail = clamp((mains_mv - 8000) / 16, 0, 255)
```

**Modo bateria:**

```text
vbat_encoded = clamp((vbat_mv - 3800) / 8, 0, 255)
```

### 7.4 Quando transmite

- Mudança de modo, faixa de bateria (estável 1 s), carga ou rede
- Fim de sessão de descarga válida (`discharge_session_end`)
- Heartbeat a cada **15 minutos**
- **Não** transmite com lâmpada ligada (proteção de energia)
- **Não** transmite nos primeiros **60 s** após boot
- **Não** transmite nos **2 s** após queda de rede
- Aguarda **10 s** após desligar lâmpada antes de TX

---

## 8. Monitor de descarga (sessão)

Observação passiva quando `mode=battery` + `load=on` + bateria válida:

| Campo UART (perfil bench) | Significado |
|---------------------------|-------------|
| `sess_dur` | Duração da sessão atual (s) |
| `t_low` | Tempo até atingir faixa `low` (4,0 V) |
| `slope` | Queda mV/min (janela 5 min) |
| `vbat_start` / `vbat_end` | Tensão início/fim da sessão |

Sessão válida (≥ 10 s) ao terminar dispara uplink LoRa com bit `discharge_session_end`.

---

## 9. Boot e temporizações

| Timer | Duração | Efeito |
|-------|---------|--------|
| Tick do loop | 50 ms | Base de debounce, SM, ADC |
| Boot grace | 5 s | Proíbe lâmpada e ignora botões |
| Supressão LoRa pós-boot | 60 s | Sem TX LoRa |
| Supressão LoRa pós-queda rede | 2 s | Evita brownout |
| Pós-desligar lâmpada | 10 s | Antes de permitir TX LoRa |
| Heartbeat LoRa | 15 min | TX se nada mudou |
| Crítica estável | 2 s | Força OFF da carga |

---

## 10. Perfis de build

| Perfil | Comando | UART J2 |
|--------|---------|---------|
| **release** (produção) | `bash scripts/ra08h-action.sh build` | **Silenciosa** — sem logs |
| **bench** (bancada) | `DP_LUMEN_BUILD_PROFILE=bench bash scripts/ra08h-action.sh build` | Linhas `DP-LUMEN mode=…`, `DBG`, `PROFILE` |

Configuração: `components/diag/diag_config.h` + `sdk/ra08h-dp-lumen/Makefile`.

---

## 11. Build, flash e validação

```bash
# Build produção (padrão)
bash scripts/ra08h-action.sh build

# Testes unitários (host, sem hardware)
bash scripts/run-host-tests.sh

# Flash (requer placa em modo BOOT + autorização)
bash scripts/ra08h-action.sh flash

# Monitor serial — apenas perfil bench
DP_LUMEN_BUILD_PROFILE=bench bash scripts/ra08h-action.sh build
bash scripts/ra08h-action.sh monitor
```

Artefato: `sdk/ra08h-dp-lumen/out/ra08h-dp-lumen.bin`

---

## 12. Diagrama de estados (simplificado)

```text
                    ┌─────────────────┐
         rede ON    │   MODO REDE     │    btn.test held
    ┌──────────────►│  load=OFF       │────────► load=ON (momentâneo)
    │               │  led azul ON    │
    │               └────────┬────────┘
    │                        │ rede OFF
    │                        ▼
    │               ┌─────────────────┐
    │   rede ON     │ MODO BATERIA    │◄── btn.power toggle
    └───────────────│  load=ON auto*  │
                    │  led verm ON    │
                    │  led azul OFF   │
                    └─────────────────┘
                    * exceto grace, critical, absent, test na queda
```

---

## 13. Referências no repositório

| Documento | Conteúdo |
|-----------|----------|
| `.specify/memory/constitution.md` | GPIO, modos, regras de produto |
| `specs/001-emergency-luminaire-firmware/spec.md` | Requisitos funcionais completos |
| `specs/003-battery-band-thresholds/spec.md` | Faixas VBAT 4,0 V / 3,8 V |
| `specs/002-battery-adc-discharge-monitor/spec.md` | ADC, sessão de descarga, LoRa v1.3 |
| `specs/003-battery-band-thresholds/contracts/telemetry-lora-v14.md` | Decodificação gateway v1.4 |
| `scripts/decode-gateway-line.py` | Decoder de linha do gateway |

---

## 14. Checklist de aceite em produção

- [ ] Com AC (J1): LED azul ON; lâmpadas OFF; `btn.test` acende lâmpada só enquanto pressionado
- [ ] Queda de AC: lâmpadas acendem em ≤ 5 s (após boot grace); LED vermelho ON
- [ ] `btn.power` em emergência alterna lâmpadas
- [ ] Com VBAT ~5,5 V em rede: LED vermelho **OFF**, `batt=normal`
- [ ] UART J2 **sem saída** com build `release`
- [ ] Gateway recebe telemetria com `product_id=4`, decode v1.4 em modo bateria
- [ ] Em `batt=critical` (≤ 3,8 V): carga não liga com `btn.power`

---

*Diponto / dp-lumen — documento gerado para handoff de engenharia.*
