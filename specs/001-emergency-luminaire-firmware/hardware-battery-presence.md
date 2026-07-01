# Hardware: presença de bateria, corrente e tensão fantasma

**Feature**: `001-emergency-luminaire-firmware`  
**Hardware ref**: `hw-dp-lumen/04. Projeto` KiCad **v0.0.1** (constituição v2.4.0)  
**Date**: 2026-06-25  
**Status**: Análise para revisão PCB / bancada — esquemático KiCad **não** versionado neste repo; validar nets no projeto hardware antes de fabricar.

## Problema de produto

Com **J3 aberto** (sem pack UP645) e **AC em J1**, o nó **+VBAT** ainda apresenta ~**6,0–7,2 V** no divisor **R12/R14 → IO8**. O firmware só mede **tensão** nesse ponto; não distingue pack real de **acoplamento** do carregador analógico (LM317 + VIPer22).

---

## O que o MCU mede hoje (v0.0.1)

```mermaid
flowchart LR
  J1[J1 AC in] --> PSU[VIPer22 + retificação]
  PSU --> R12V[+12V rail]
  R12V --> DIV11[R13/R15 divider]
  DIV11 --> IO11[IO11 ADC_IN0]
  PSU --> CHG[LM317 carregador ~6V/450mA]
  CHG --> VBAT[+VBAT net]
  J3[J3 bateria] --> VBAT
  VBAT --> DIV8[R12/R14 divider]
  DIV8 --> IO8[IO8 ADC_IN1]
  VBAT --> Q5[Q5 SPOTLIGHT]
  Q5 --> LAMP[LED1/LED2 6V]
  IO14[IO14 SPOTLIGHT.EN] --> Q5
```

| Entrada MCU | Sinal KiCad | Função | Mede corrente? |
|---|---|---|---|
| IO8 | `ADC_IN1` | Tensão +VBAT (÷11) | **Não** |
| IO11 | `ADC_IN0` | Tensão rail +12V (÷11) | **Não** |
| IO14 | `SPOTLIGHT.EN` | Saída — gate Q5 (JSM80N03D via R24) | — |

**Conclusão v0.0.1**: **não há shunt, nem amplificador, nem pino ADC** para corrente de carga ou de bateria. Medir corrente com o hardware atual **não é possível** sem instrumento externo (multímetro em J3).

---

## Por que há ~6 V sem bateria

Caminho elétrico típico (confirmar no KiCad):

1. **AC on** → rail +12V ativo → **LM317** mantém saída de carga no net **+VBAT**.
2. **J3 aberto** → sem carga significativa no pack, mas o **nó +VBAT** continua ligado ao carregador e ao **divisor de sense** (R12/R14).
3. O divisor apresenta impedância alta (~11 kΩ equivalente); o carregador “vê” uma carga leve e o nó flutua em tensão de regime (~6–7 V) — **tensão fantasma**, não SOC.

Firmware Phase 16 mitiga com `COUPLED_ABSENT` (6000–6699 mV + `mains=1`), mas **não resolve** J3 aberto lendo **≥ 6,7 V** por acoplamento.

---

## Opções de hardware (revisão PCB)

### A. Shunt de corrente + ADC (recomendado para “tem bateria?”)

**Onde colocar** (prioridade — confirmar nets no esquemático):

| Local | O que mede | Prós | Contras |
|---|---|---|---|
| **1. Retorno do carregador para +VBAT** (série LM317 → J3) | Corrente de carga `I_charge` | J3 aberto + AC: `I ≈ 0` ou só leakage; pack carregando: `I > 50–100 mA` | Requer amp/seção de shunt + **3.º canal ADC** (GPIO livre) |
| **2. Terminal negativo de J3** (série pack) | Corrente do pack | Distingue descarga real em emergência | Não ajuda com J3 aberto em repouso no AC |
| **3. High-side em +VBAT após J3** | Corrente entrada/saída do pack | Boa para presença + carga | Mais complexo (amp high-side) |

**Implementação sugerida (v0.0.2)**:

```text
LM317 OUT ──[ R_SHUNT 0.1Ω ]── +VBAT ── J3+
                │
                └── AMP (ex. INA199) ── filtro RC ── ADC_INx (novo GPIO)
```

- `R_SHUNT`: 50–200 mΩ (perda < 50 mV @ 450 mA nominal).
- Limiar firmware (após calibração): com `mains=1`, `I_charge < I_MIN` por ≥ 5 s → `batt=absent`.
- **Exige**: emenda constituição (GPIO + função elétrica) + spec antes de implementar.

### B. Pull-down no sense (R12/R14)

Resistor adicional **Rpd** (ex. 100 kΩ–470 kΩ) de **ADC_IN1** ou nó intermediário para GND:

- J3 aberto → nó cai **< 4,5 V** → faixa `absent` simples.
- **Risco**: altera divisão com pack instalado — recalcular R12/R14/Rpd e calibrar ADC.

### C. Detecção mecânica em J3

Micro-switch / pino `BAT_PRESENT` no holder — **mais robusto** que inferir por tensão/corrente.

---

## Teste ativo de sag (SPOTLIGHT) — viável no v0.0.1?

**Ideia**: pulso curto em **SPOTLIGHT.EN** (IO14) e medir **ΔVBAT** em IO8 antes/depois.

### Topologia relevante

- Lâmpadas **6 V** via **Q5** (`SPOTLIGHT.EN`, HIGH = ON).
- Carga das lâmpadas provavelmente no net **+VBAT** (paralelo ao pack) — **confirmar** que `SPOTLIGHT` não alimenta só +12V.

### Comportamento esperado (hipótese para bancada)

| Cenário | AC | J3 | ΔVBAT em pulso ~100 ms |
|---|---|---|---|
| Pack UP645 instalado | on/off | conectado | **Pequeno** (capacitância do pack + ESR baixa) |
| J3 aberto | on | aberto | **Maior ou perfil diferente** (nó de alta impedância / só carregador) |
| Pack + AC carregando | on | conectado | Δ misto — carregador pode compensar |

### Riscos elétricos / de produto

| Risco | Severidade | Mitigação |
|---|---|---|
| Flash visível das lâmpadas no AC | Baixa (UX) | Pulso ≤ 100 ms, só em `mode=mains`, `load=off` |
| Corrente extra no LM317 com J3 aberto | Média | **Medir** corrente do carregador na bancada antes de firmware; abortar se > spec 450 mA |
| Brownout / IWDG durante pulso + LoRa | Média | Não combinar com TX LoRa; só com `vbat_mv` confortável |
| Falso positivo se lâmpadas não puxam de +VBAT | Alta | **Obrigatório** confirmar netlist: carga tem de estar no mesmo nó que IO8 |

**Veredito**: teste de sag **pode ser** aceitável no hardware atual **somente após QS-21** (abaixo). **Não implementar em firmware** sem matriz preenchida e OK do responsável hardware.

### Sequência segura proposta (firmware futuro — Phase 17)

```text
Pré-condições: mains=1, load=off, batt não critical, vbat_mv > 5500, LoRa idle
1. Amostrar VBAT (N=4, mediana)
2. SPOTLIGHT ON por 2–4 ticks (100–200 ms)
3. Amostrar VBAT (N=4, mediana)
4. SPOTLIGHT OFF
5. Se ΔV < LIMIAR_PACK → absent; se ΔV ≥ LIMIAR_PACK → manter classificação por tensão
```

---

## Procedimento de bancada QS-21 (validar sag + corrente)

**Pré-requisitos**: multímetro, opcional pinça CC; AC em J1; firmware com `vbat_mv` no UART.

| Passo | Setup | Medir | Anotar |
|---|---|---|---|
| 1 | J3 **aberto**, AC on | `vbat_mv` UART; V J3; **I** no fio de carga (mA) | |
| 2 | Pack instalado ~6,5 V, AC on | idem | |
| 3 | Pack instalado, AC **off** | idem | |
| 4 | Repouso AC on, J3 aberto | Segurar `btn.test` 200 ms (lâmpadas ON) — **ΔV** J3 e `vbat_mv` | |
| 5 | Repouso AC on, pack ~6,5 V | idem passo 4 | |
| 6 | Confirmar no KiCad | Net de **Q5 dreno/fonte** vs **+VBAT** | |

**Critério para seguir com firmware de sag**:

- ΔVBAT com pack **claramente menor** que sem pack (ex. ≥ 150 mV de diferença no limiar), **e**
- Corrente de carregador com J3 aberto durante pulso **< 450 mA**, **e**
- Netlist confirma lâmpadas no +VBAT.

Registrar em `implementation-notes.md` (matriz phantom).

---

## Matriz de decisão (resumo)

| Método | Hardware v0.0.1 | Confiabilidade | Próximo passo |
|---|---|---|---|
| Só tensão + `COUPLED_ABSENT` | Sim (firmware) | Baixa–média | QS-13/16 |
| Corrente de carga (shunt) | **Não** | Alta | PCB v0.0.2 + ADC |
| Pull-down sense | **Não** | Média | Revisão R12/R14 |
| Presença mecânica J3 | **Não** | Muito alta | PCB + GPIO |
| Sag via SPOTLIGHT | GPIO só | Média (se QS-21 OK) | QS-21 → Phase 17 |

---

## Referências no repositório

- Constituição: `.specify/memory/constitution.md` — IO8/IO11/IO14, LM317/VIPer22, J3
- `research.md` §9 (absent), §19 (phantom/coupled), §5 (Q5/R24)
- `plan.md` Phase 16 — opções C/D/E
- Carregador: **6 V / 450 mA** (constituição Product constraints)

## Ações recomendadas

1. **Produto atual**: executar **QS-21**; preencher matriz em `implementation-notes.md`.
2. **Hardware**: avaliar **shunt no retorno de carga** (opção A) para v0.0.2 — melhor ROI para “sem bateria”.
3. **Firmware**: manter `COUPLED_ABSENT`; **não** ativar sag automático até QS-21 passar.
4. Abrir emenda de constituição antes de qualquer **novo pino ADC** ou GPIO de presença.
