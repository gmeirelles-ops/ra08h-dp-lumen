# Feature Specification: Emergency Luminaire Firmware

**Feature Branch**: `001-emergency-luminaire-firmware`

**Created**: 2026-06-24

**Status**: Draft — dual mode AC + battery emergency (restored 2026-06-25)

> **Nomenclatura (2026-06-25)**: identificadores C em português — [nomenclatura-codigo.md](./nomenclatura-codigo.md).

**Product scope**: Firmware opera com rede presente (`AC_DETECT` = 1) em modo AC e
com rede ausente em modo bateria (emergência automática, toggle `btn.power`).
US4 (pânico LoRa) permanece fora desta fase de implementação.

**Input**: Firmware para controle e monitoramento de luminária de emergência com
bateria UP645 SEG (chumbo-ácido 6V 4.5Ah), lâmpadas 6V, indicação visual,
detecção de rede, proteção de bateria e telemetria LoRa (sem comandos remotos).

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Operação de emergência na bateria (Priority: P1)
Quando a rede elétrica falha, a luminária deve iluminar automaticamente o ambiente
usando a bateria de backup, permitir que o usuário desligue as lâmpadas para
preservar energia e alertar quando a bateria estiver fraca ou em risco crítico.

**Why this priority**: Garante a função essencial de segurança da luminária de
emergência — iluminação automática em queda de energia e proteção da bateria.

**Independent Test**: Simular ausência de rede com bateria carregada; verificar
acendimento automático das lâmpadas, indicadores corretos e resposta ao botão
de power sem rede presente.

**Acceptance Scenarios**:

1. **Given** rede presente e lâmpadas desligadas, **When** a rede é removida,
   **Then** as lâmpadas principais acendem automaticamente em até 1 segundo e
   o indicador de rede apaga.
2. **Given** modo bateria com lâmpadas ligadas, **When** o usuário pressiona
   `btn.power`, **Then** as lâmpadas alternam entre ligado e desligado.
3. **Given** modo bateria, **When** o usuário pressiona `btn.test`, **Then**
   nada acontece (botão ignorado).
4. **Given** modo bateria, **When** a tensão da bateria cai para 5.8V ou menos,
   **Then** o indicador de bateria fraca acende.
5. **Given** modo bateria com lâmpadas ligadas, **When** a tensão da bateria
   cai para 5.4V ou menos, **Then** as lâmpadas desligam e permanecem forçadas
   OFF (faixa `critical`), com o dispositivo ainda em modo bateria e diagnóstico
   ativo (sem hibernação).
6. **Given** modo bateria em faixa `critical`, **When** a rede retorna,
   **Then** o dispositivo entra em modo rede com regras normais de rede.
7. **Given** modo bateria em faixa `critical`, **When** a tensão sobe acima de
   5.4V, **Then** regras de modo bateria retomam e `btn.power` volta a alternar
   a carga.

---

### User Story 2 - Operação com rede presente (Priority: P1)

Com energia da rede disponível, a luminária recarrega a bateria (via hardware),
mantém as lâmpadas desligadas por padrão, indica status de rede e carga, e
permite teste de manutenção das lâmpadas.

**Why this priority**: Operação diária segura — recarga passiva, indicação clara
para o instalador e teste de lâmpadas sem depender da bateria.

**Independent Test**: Aplicar rede elétrica com bateria em diferentes níveis de
carga; verificar indicadores, botão de teste e que lâmpadas permanecem off até
teste manual.

**Acceptance Scenarios**:

1. **Given** rede presente, **When** o dispositivo está em operação normal,
   **Then** o indicador de rede permanece ligado e as lâmpadas permanecem
   desligadas por padrão.
2. **Given** rede presente e bateria com tensão ≥ 6.7V, **When** o sistema
   avalia o estado da bateria, **Then** o indicador de bateria carregada acende.
3. **Given** rede presente e bateria com tensão ≤ 5.8V, **When** o sistema
   avalia o estado da bateria, **Then** o indicador de bateria fraca acende.
4. **Given** rede presente, **When** o técnico mantém `btn.test` pressionado,
   **Then** as lâmpadas LED1/LED2 acendem enquanto o botão estiver pressionado
   e apagam imediatamente ao soltar (teste momentâneo, sem latch/toggle).
5. **Given** rede presente, **When** o usuário pressiona `btn.power`, **Then**
   nada acontece (botão ignorado).
6. **Given** rede presente, **When** a rede é removida, **Then** o dispositivo entra em
   modo bateria com lâmpadas ON automaticamente (exceto se `btn.test` estiver pressionado
   no instante da queda).
7. **Given** modo bateria, **When** a rede retorna, **Then** o dispositivo retoma
   regras de modo AC (QS-01) sem latch de teste.

---

### User Story 3 - Telemetria LoRa para gestão de frota (Priority: P3)

Operadores de frota precisam receber remotamente o status da rede elétrica e da
bateria de cada luminária, sem enviar comandos de controle nesta versão.

**Why this priority**: Permite monitoramento centralizado sem alterar a lógica
local crítica de emergência; comandos remotos ficam para versão futura.

**Independent Test**: Com gateway LoRa disponível, provocar mudanças de rede e
nível de bateria; confirmar que telemetria reflete o estado em tempo aceitável.

**Acceptance Scenarios**:

1. **Given** dispositivo operando normalmente, **When** o estado de rede ou faixa
   de bateria muda, **Then** uma atualização de telemetria é enviada em até 60
   segundos.
2. **Given** dispositivo em modo rede com bateria carregada, **When** telemetria
   é transmitida, **Then** o pacote indica rede presente e bateria na faixa
   carregada.
3. **Given** dispositivo em modo bateria com bateria fraca, **When** telemetria
   é transmitida, **Then** o pacote indica rede ausente e bateria na faixa fraca.
4. **Given** qualquer mensagem recebida via rádio, **When** contém comando de
   controle remoto, **Then** o dispositivo ignora o comando e mantém comportamento
   local inalterado.

---

### User Story 4 - Alerta de pânico LoRa (Priority: P4) — **FORA DE ESCOPO (AC-only)**

> **Variante AC-only**: Pânico dependia de long-press em modo bateria (US4). Sem modo
> bateria, US4 permanece documentada para variante futura; não implementar nesta fase.

Operadores de segurança precisam que o ocupante dispare um **alerta de pânico**
remoto via LoRa (compatível com o gateway `ra08h-dp-comm`), **sem alterar** a lógica
de emergência da luminária (US1/US2) nem a telemetria de frota (US3). Comportamento
espelha o firmware de referência `ra08h-panic` (port additive).

**Why this priority**: Adiciona capacidade de pânico ao mesmo hardware dp-lumen;
não substitui iluminação de emergência nem testes de manutenção.

**Independent Test**: Em modo bateria, long-press em `btn.power` (≥ 3 s); confirmar
`panic=active` na UART, `status_flags` bit2 no gateway, e que short-press ainda
alterna lâmpadas (US1).

**Acceptance Scenarios**:

1. **Given** modo bateria e pânico inativo, **When** o usuário mantém `btn.power`
   pressionado por ≥ 3 s, **Then** o pânico entra em **ativo**, UART mostra
   `panic=active`, e um uplink LoRa imediato é enviado com `panic_active` (bit2).
2. **Given** pânico ativo, **When** passam 30 s sem cancelamento, **Then** o
   dispositivo retransmite o alerta (repeat interval).
3. **Given** pânico ativo, **When** o usuário mantém `btn.power` ≥ 3 s novamente,
   **Then** o pânico volta a **inativo** e o bit2 do próximo uplink é 0.
4. **Given** pânico ativo, **When** passam 5 min sem cancelamento manual,
   **Then** o pânico limpa automaticamente (auto-clear).
5. **Given** modo rede (mains presente), **When** o usuário pressiona `btn.power`
   (curto ou longo), **Then** o pânico **não** é acionado (`btn=ignored:power` US2).
6. **Given** modo bateria com faixa `critical` (VBAT ≤ 5.4V), **When** qualquer
   gesto de botão, **Then** pânico permanece inativo (`btn.power` não aciona
   pânico; carga permanece OFF).
7. **Given** pânico ativo, **When** o usuário faz short-press em `btn.power`,
   **Then** as lâmpadas ainda alternam (US1) e o pânico **permanece** ativo até cancel.

---

### User Story 6 — Sensores e indicadores coerentes com o hardware (Priority: P1.5)

Técnicos em bancada e em campo precisam que a detecção de rede e bateria reflita
as condições físicas reais, que os indicadores visuais correspondam ao diagnóstico
serial e que ausência de bateria não seja confundida com carga completa.

**Why this priority**: Sem leitura confiável de sensores e saídas GPIO corretas,
as histórias US1 e US2 não são verificáveis em hardware real; erros de ADC ou
estado contraditório no UART impedem diagnóstico em campo.

**Independent Test**: Com AC em J1 e bateria ausente em J3, verificar modo rede,
`batt=absent` e LEDs físicos alinhados ao UART; repetir com AC off e bateria
carregada; comparar tensões UART com multímetro.

**Acceptance Scenarios**:

1. **Given** AC nominal em J1 e bateria carregada em J3, **When** boot ou reset,
   **Then** em até 1 s o dispositivo reporta modo rede, rede presente, indicador de
   rede acende e `led.load` permanece **OFF**; lâmpadas permanecem desligadas por padrão.
2. **Given** AC em J1 e **sem** bateria em J3, **When** boot estável por ≥ 2 s,
   **Then** a bateria NÃO é classificada como `charged`, `led.load` permanece
   OFF e o dispositivo não entra em emergência de bateria apenas por leitura
   inválida.
3. **Given** sem AC e bateria carregada, **When** boot, **Then** modo bateria,
   indicador de rede OFF, `led.load` ON e lâmpadas ON.
4. **Given** qualquer modo com bit `led` = 1 no diagnóstico serial, **When**
   observação visual, **Then** o LED físico correspondente (status / battery /
   load) está aceso.
5. **Given** `load=on` no diagnóstico serial, **When** observação visual,
   **Then** a lâmpada SPOTLIGHT está acesa.
6. **Given** técnico em bancada, **When** captura diagnóstico serial, **Then**
   cada linha inclui tensões medidas (`mains_mv`, `vbat_mv`) para calibração,
   sem expor credenciais ou chaves de rádio.
7. **Given** bateria medindo ~6.9 V em J3 e AC nominal em J1 (+12V rail ativo),
   **When** técnico compara multímetro com UART, **Then** `vbat_mv` está dentro de
   ±10 % de J3, `mains_mv` está dentro de ±10 % do rail +12V (não da tensão AC
   bruta em J1), e `mains=1` com `mode=mains` após estabilização; LEDs e botões
   de teste respondem conforme modo rede.

---

### User Story 7 — Confiabilidade operacional sem reset (Priority: P1.5)

Técnicos de bancada e operadores de frota precisam que o dispositivo opere em rede
por horas sem reinício espontâneo, transmita telemetria LoRa no heartbeat e mantenha
GPIO, ADC e UART responsivos durante todo o ciclo de vida em campo.

**Why this priority**: Resets não planejados (`iwdg`, `bor`) invalidam telemetria,
confundem diagnóstico e podem causar flash de lâmpadas — inaceitável em luminária
de emergência em operação contínua.

**Independent Test**: AC em J1, `load=off`, monitor serial 30 min; zero linhas
`DP-LUMEN BOOT` com `reset_reason=iwdg`/`bor`; gateway recebe ≥1 frame após ~60 s.

**Acceptance Scenarios**:

1. **Given** rede presente e operação estável, **When** o dispositivo roda 30 min
   sem intervenção, **Then** nenhum reset não solicitado ocorre e heartbeat UART
   continua ≤ 2 s (FR-033).
2. **Given** janela pós-boot de supressão LoRa expirada (~60 s), **When** primeiro
   TX de telemetria dispara, **Then** o loop supervisório não trava (`stage=end`
   continua) e gateway recebe frame válido em 95 % das execuções.
3. **Given** falha de TX LoRa irrecuperável (> 3 s), **When** timeout do driver
   expira, **Then** supervisão ADC→GPIO→UART retoma no próximo tick de 50 ms.
4. **Given** qualquer boot ou reset, **When** primeira linha UART aparece,
   **Then** `reset_reason` identifica causa (`power_on`, `iwdg`, `bor`, etc.).

---

### Edge Cases

- Flapping de detecção de rede na fronteira do limiar: o sistema deve estabilizar
  a transição de modo sem oscilar lâmpadas ou indicadores mais de uma vez por
  evento real de queda/retorno.
- Queda de rede com `btn.test` pressionado: ao detectar `AC_DETECT` = 0, `SPOTLIGHT`
  MUST desligar imediatamente (fim do teste momentâneo); permanece OFF.
- Queda de rede: lâmpadas acendem automaticamente (modo bateria), exceto se `btn.test`
  pressionado no instante da queda.
- Retorno de rede após modo bateria: regras de modo AC; sem estado de teste persistente.
- Falha ou indisponibilidade do rádio LoRa: operação local de emergência continua
  sem degradação.
- Repique mecânico de botão dentro de 50 ms: conta como um único pressionamento.
- Long-press de pânico (≥ 3 s) no mesmo botão que alterna lâmpadas em modo bateria:
  short-press (< 3 s) MUST continuar a alternar carga; long-press MUST acionar/cancelar
  pânico sem travar a máquina de emergência.
- Pânico ativo durante queda de rede: lâmpadas seguem US1 (auto-on); pânico não
  desliga proteção de bateria.
- AC presente com bateria ausente (J3 aberto): modo rede; sem indicar carga
  completa; sem emergência falsa por leitura de VBAT flutuante ou acoplada.
- AC ausente com bateria ausente: `mode=battery`; lâmpadas OFF; indicadores conforme
  banda; telemetria pode reportar AC ausente e `batt=absent`.
- Leitura ADC instável na fronteira de limiar: manter histerese existente
  (200 ms para rede; bandas VBAT com histerese de saída de `low`).
- Reset manual (J2 pin 6): boot completo; primeira linha de diagnóstico em ≤ 2 s
  após condições estáveis (além do heartbeat periódico de ~10 s).
- Firmware travado no primeiro estado (UART para, LEDs não seguem queda de AC):
  sintoma de loop bloqueado — ver FR-037/FR-038; QS-19.
- Queda de AC com rail +12V em ~0 V: MUST tratar como rede ausente (FR-040); não
  ignorar leitura ADC abaixo de 500 mV no filtro de mains.

## Requirements *(mandatory)*

### Functional Requirements

**Detecção e modos**

- **FR-001**: O sistema MUST detectar presença de rede elétrica via sinal lógico
  `AC_DETECT` (1 = rede presente, 0 = rede ausente).
- **FR-002**: O sistema MUST aplicar histerese na detecção de rede para evitar
  oscilação rápida entre modos (detalhes de limiar na fase de planejamento).
- **FR-003**: Com `AC_DETECT` = 1, as lâmpadas principais MUST permanecer
  desligadas por padrão (exceto durante teste momentâneo `btn.test`).
- **FR-004**: Com `AC_DETECT` = 0, o sistema MUST acender as lâmpadas principais
  automaticamente em até 1 segundo (transição para modo bateria), exceto se `btn.test`
  estiver pressionado no instante da queda ou bateria em faixa `critical`/`absent`.

**Indicadores visuais**

- **FR-005**: `led.status` MUST estar ligado somente quando `AC_DETECT` = 1.
- **FR-006**: `led.battery` MUST estar ligado quando VBAT ≤ 5.8V (ambos os modos).
- **FR-007**: `led.load` em modo rede (`AC_DETECT` = 1): MUST estar ligado quando a
  bateria **não** está na faixa `charged`, `critical` nem `absent` (proxy de
  carregamento — firmware não lê corrente de carga). MUST apagar quando VBAT ≥ 6,7 V
  (faixa `charged`).
- **FR-007a**: `led.load` em modo bateria (`AC_DETECT` = 0): MUST estar ligado quando
  VBAT ≥ 6,7 V (faixa `charged`); caso contrário OFF.

**Botões**

- **FR-008**: `btn.test` MUST ligar as lâmpadas LED1/LED2 **somente enquanto
  estiver pressionado** (teste momentâneo) e somente quando `AC_DETECT` = 1; ao
  ser solto, as lâmpadas MUST desligar. NÃO MUST haver latch/toggle.
- **FR-009**: Com `AC_DETECT` = 0, `btn.power` MUST alternar `SPOTLIGHT` ON/OFF,
  exceto em faixa `critical` ou `absent`.
- **FR-010**: `btn.test` MUST ser ignorado quando `AC_DETECT` = 0.
- **FR-011**: `btn.power` MUST ser ignorado quando `AC_DETECT` = 1.
- **FR-012**: Ambos os botões MUST usar debounce de 50 milissegundos.
- **FR-012a**: Com `AC_DETECT` = 1, fora do teste momentâneo (`btn.test` solto),
  `SPOTLIGHT.EN` MUST permanecer desligada por padrão.
- **FR-012b**: Ao entrar em modo bateria (`AC_DETECT` = 0), `SPOTLIGHT` MUST acender
  automaticamente (exceto edge case com `btn.test` pressionado na queda).
- **FR-012c**: Por **5 s** após cada reset de firmware (`BOOT_GRACE_TICKS` = 100 ciclos
  de 50 ms), `SPOTLIGHT` MUST permanecer **OFF** independentemente do modo ou de FR-012b.
  Indicadores (`led.*`) e diagnóstico UART seguem a SM; `btn.test` e `btn.power` MUST NOT
  acender lâmpadas durante o grace. Após o grace, FR-012b e demais regras de carga aplicam
  normalmente (US1 auto-on preservado).

**Matriz estrita de LED/botão (fonte de verdade)**

Com `AC_DETECT` = 1 (`mode=ac`):

- `led.status`: ON
- `led.battery`: ON se bateria baixa; caso contrário OFF
- `led.load`: ON se bateria **ainda não carregada** (normal ou low); OFF se `charged`,
  `critical` ou `absent` (proxy de carregamento em andamento)
- `btn.power`: ignorado
- `btn.test`: liga `SPOTLIGHT` enquanto pressionado; desliga ao soltar (momentâneo)
- `SPOTLIGHT`: OFF por padrão (ON apenas durante teste pressionado)

Com `AC_DETECT` = 0 (`mode=battery`):

- `led.status`: OFF
- `led.battery`: ON se bateria baixa; caso contrário OFF
- `led.load`: ON se bateria carregada; caso contrário OFF
- `btn.power`: alterna `SPOTLIGHT` ON/OFF (exceto critical/absent)
- `btn.test`: ignorado
- `SPOTLIGHT`: ON ao entrar (auto-on); toggle via `btn.power`

Faixa `critical` (VBAT ≤ 5.4V) com `AC_DETECT` = 1:

- `SPOTLIGHT`: OFF se teste momentâneo não estiver ativo; durante `btn.test` pressionado
  a carga pode acender para teste de manutenção (mesma regra FR-008).
- Indicadores seguem regras AC acima (`led.battery` ON em critical ⊆ low).

**Bateria e proteção**

- **FR-013**: O sistema MUST monitorar continuamente a tensão da bateria via
  `V_BATT_ADC`.
- **FR-014**: Quando VBAT ≤ 5.4V (`critical`), `SPOTLIGHT` MUST permanecer OFF
  exceto durante teste momentâneo com `AC_DETECT` = 1 e `btn.test` pressionado.
- **FR-015**: Quando VBAT sobe acima de 5.4V saindo de `critical` em modo bateria,
  `btn.power` MUST voltar a alternar a carga.
- **FR-016**: O carregamento da bateria com rede presente é realizado pelo circuito
  analógico; o firmware MUST NOT controlar o carregador.

**Telemetria LoRa (uplink apenas — LoRa P2P)**

A telemetria usa **LoRa P2P cru** (sem LoRaWAN/join), wire-compatível com o gateway
`ra08h-dp-comm`. Detalhes de rádio, framing e payload em
[`contracts/telemetry-lora.md`](./contracts/telemetry-lora.md).

- **FR-017**: O sistema MUST transmitir telemetria contendo `product_id`
  (provisório `4`), presença de rede, porcentagem da bateria (0–100 %), estado da
  carga das lâmpadas, **estado dos três LEDs indicadores** (`led_status`,
  `led_battery`, `led_load`), **modo bateria** (`mode_battery`) e **rail +12V
  codificado** (`mains_rail`), conforme [`contracts/telemetry-lora.md`](./contracts/telemetry-lora.md) v1.1.
- **FR-018**: O sistema MUST retransmitir telemetria quando o modo operacional,
  a faixa de bateria, o estado da carga, a presença de rede, **qualquer LED
  indicador** ou **`mains_rail`** (variação ≥ 2 unidades, ~32 mV) mudar.
- **FR-019**: O sistema MUST transmitir telemetria periódica em intervalo máximo
  de 15 minutos durante operação normal (heartbeat).
- **FR-020**: Comandos remotos via rádio MUST NOT alterar o comportamento do
  dispositivo nesta versão (rádio configurado apenas para transmissão).

**Diagnóstico**

- **FR-021**: O sistema MUST registrar estados operacionais (modo, faixa de bateria,
  estado das lâmpadas, botões ignorados) para suporte em campo via interface de
  diagnóstico local.
- **FR-022** a **FR-027**: **FORA DE ESCOPO (AC-only)** — pânico LoRa requer modo bateria.

**Sensores, GPIO e coerência em bancada (US6)**

- **FR-028**: Com rede elétrica presente dentro da faixa nominal do produto, o
  dispositivo MUST reportar rede presente após filtro de estabilidade, em até
  1 s desde boot ou reset.
- **FR-029**: Com conector de bateria aberto (sem pack em J3) **ou** leitura de
  tensão fantasma/acoplada pelo carregador com rede presente (perfil `absent`
  acoplado, research §19), o dispositivo MUST NOT classificar bateria como
  `charged` nem acender `led.load` por leitura inválida.
- **FR-030**: MUST existir faixa **bateria ausente** (`absent`), distinta de
  `normal` e `charged`, usada para indicadores e modo operacional seguro. Inclui
  tensão fora da janela SLA (< 4,5 V ou > 8,5 V) **e**, com `mains=1`, tensão
  em J3 na janela calibrável `COUPLED_ABSENT` (provisório 6,0–7,2 V em
  `bateria_mv`) típica de J3 aberto com acoplamento do carregador analógico.
- **FR-031**: Diagnóstico serial MUST permanecer internamente coerente: campos
  `bateria`, `led` e `carga` derivados da mesma avaliação de estado — sem combinações
  contraditórias (ex.: `bateria=carregada` com terceiro dígito de `led` = 0 enquanto
  regras de indicador exigem `led_carga` ON).
- **FR-032**: Em bancada, diagnóstico serial MUST expor tensões medidas em mV
  (`rede_mv`, `bateria_mv`) em cada linha, para calibração, sem alterar o contrato
  LoRa de telemetria.
- **FR-033**: Após boot ou reset com condições estáveis, a primeira linha de
  diagnóstico MUST aparecer em até 2 s (independente do heartbeat periódico).
- **FR-034**: `rede_mv` MUST refletir o rail +12V (presença de rede via divisor
  R13/R15), e `bateria_mv` MUST refletir a tensão em J3 (+VBAT); os dois MUST
  correlacionar com multímetro em bancada (±10 %). Tensão AC em J1 (ex.: 127 V)
  não é lida diretamente — apenas o rail +12V derivado.
- **FR-035**: Leituras ADC MUST usar API única (`placa_adc_amostrar`); proibido
  permutar canais ou valores em `main` ou em outra camada de aplicação. Limiares
  de rede calibrados em bancada: enter ≥ 10 V, exit ≤ 9 V no rail +12V; faixa
  `ausente` alta ≥ 8,5 V em `bateria_mv` (pack 6V com carga ativa pode ler 7,0–7,5 V).
- **FR-036**: Presença de rede MUST ser avaliada lendo o rail +12V em **IO11**
  (`trilho_mv`) em intervalo de **1 s**; `rede_presente=1` → `modo=rede`;
  `rede_presente=0` → `modo=bateria`. Bateria em J3 (IO8) amostrada a cada 50 ms.
  Modo e botões MUST usar `trilho_mv` / `bateria_j3_mv`.

**Loop de supervisão (não bloqueante)**

- **FR-037**: O firmware MUST executar um **loop contínuo** (~50 ms) que em **cada**
  iteração, nesta ordem, atualiza: ADC → antirruído → máquina de estados → saídas GPIO
  (lâmpadas e LEDs) → diagnóstico UART. Esse caminho MUST NOT ser omitido por telemetria
  LoRa nem por TX pendente.
- **FR-038**: Transmissão LoRa MUST ser **não bloqueante** no caminho de supervisão:
  `radio_lora_enviar` assíncrono + `radio_lora_processar` por tick; falha ou TX em curso MUST
  NOT impedir atualização de `rede_presente`, botões ou indicadores.
- **FR-039**: MUST NOT haver TX LoRa obrigatório **antes** do primeiro ciclo completo do
  loop de supervisão (boot). Primeira telemetria após init estável no `while (1)`.

**Saúde da bateria por descarga (Phase 18)**

- **FR-043**: Com `mode=battery` e `load=on`, o firmware MUST registrar uma **sessão de
  descarga** passiva: `vbat_start_mv`, duração, `t_to_low_sec` (até faixa `low`), e
  `slope_mv_per_min` (janela 5 min). Sessões MUST NOT iniciar durante boot grace (FR-012c)
  nem com `batt=absent`/`critical` no início.
- **FR-044**: Ao fim de sessão válida (≥ 10 s sob carga), o firmware MUST calcular `soh_pct`
  vs `baseline_t_to_low_sec` e classificar `health` ∈ {`unknown`,`good`,`degraded`,`replace`}.
  A primeira sessão válida com `t_to_low` MUST estabelecer baseline se ausente.
- **FR-045**: Métricas MUST persistir em flash (página usuário `0x0801F000`, schema `BHS1`
  v1, ring 8 sessões). Falha de flash MUST NOT bloquear emergência — degradar para `unknown`.
- **FR-046**: Diagnóstico UART MUST expor `health`, `soh`, `t_low`, `slope` (ver contrato).
- **FR-047**: Telemetria LoRa: em `mode=battery`, byte 3 MUST carregar `soh_pct` (0–100,
  255=unknown); em `mode=mains`, byte 3 permanece `mains_rail`. Bit 7 de `status_flags`
  MUST ser 1 em uplink de fim de sessão de descarga.

**Mains filter and status LED on grid loss**

- **FR-040**: Quando `trilho_mv` (IO11) &lt; `PLACA_ADC_MIN_VALIDO_MV` (500 mV), o filtro
  de presença de rede MUST tratar a rede como **ausente** (não ignorar a amostra).
- **FR-041**: Na transição estável para modo bateria, `led_rede` MUST apagar no
  próximo `sm_luminaria_aplicar_saidas` (≤ 50 ms após `rede_presente=0`).
- **FR-042**: Por até 2 s após borda `rede_presente` 1→0, telemetria LoRa MAY ser
  suprimida para evitar brownout; o caminho supervisório ADC→GPIO→UART MUST continuar.
- **FR-048**: Telemetria LoRa MUST NOT ser suprimida **somente** por faixa `low` ou
  `critical` de bateria ou por `vbat_mv` abaixo de 6,2 V. O payload MUST refletir
  `battery_pct` real (incluindo 0 % em `critical`). Supressão permitida apenas com
  `load=on`, janela pós-boot, borda 1→0 (FR-042) ou `lora_busy`.

**Confiabilidade operacional (Phase 19)**

- **FR-049**: Em operação nominal (`mains=1`, `load=off`, hardware saudável), o
  firmware MUST NOT reiniciar por IWDG durante soak de **30 min** contínuos.
- **FR-050**: Vetores de interrupção LoRa (`LORA_IRQHandler` → `RadioOnDioIrq`) e
  RTC (`RTC_IRQHandler` → `RtcOnIrq`) MUST estar implementados — pré-requisito para
  TX LoRa não bloqueante (FR-038).
- **FR-051**: Toda espera ativa em periférico (ADC EOC, SPI LoRa, BUSY SX126x, FIFO
  UART) MUST ter limite de iterações e alimentar IWDG em spins longos.
- **FR-052**: Gravação flash de saúde (`0x0801F000`) MUST usar feeds antes/entre/
  depois de erase/program e MUST NOT bloquear o loop por mais da metade do timeout IWDG.
- **FR-053**: Perfil **release** (padrão CI/frota): diagnóstico produto (`mode=…`)
  ativo; perfil **bench** opt-in adiciona heartbeat DBG de estágio de loop.
- **FR-054**: Em falha irrecuperável de TX LoRa (> 3 s ocupado), o driver MUST
  liberar estado de TX e permitir próximo ciclo sem travar supervisão.
- **FR-055**: Logs de boot MUST expor `reset_reason` para distinguir `iwdg`, `bor`,
  `power_on` e demais causas documentadas.

### Key Entities

- **OperatingMode**: `AcActive` quando `AC_DETECT` = 1; `BatteryEmergency` quando
  `AC_DETECT` = 0.
- **BatteryBand**: faixa derivada de `V_BATT_ADC` — `Charged` (≥ 6.7V), `Normal`
  (> 5.8V e < 6.7V), `Low` (≤ 5.8V e > 5.4V), `Critical` (≤ 5.4V), `Absent`
  (pack desconectado — leitura fora da faixa válida de bateria 6V instalada).
- **LoadState**: estado das lâmpadas principais — `On` ou `Off`.
- **TelemetrySnapshot**: instantâneo uplink — `product_id`, flags (mains, load,
  panic, LEDs, mode_battery), `battery_pct`, `mains_rail`. Payload **4 bytes**
  conforme `contracts/telemetry-lora.md` v1.1.
- **PanicState**: `Idle`, `Active`, `Cooldown` — alerta de pânico latched para LoRa.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: Com rede presente, o indicador de rede está visível em 100% dos
  ciclos de teste em bancada (mínimo 20 ciclos).
- **SC-002**: Na queda de rede, as lâmpadas acendem automaticamente em 100% dos testes
  (mínimo 10 quedas simuladas); transição para `mode=battery` em até 2 s (FR-036 poll 1 s).
- **SC-003**: Em 100 acionamentos debounced, `btn.test` só acende lâmpadas enquanto
  pressionado e somente com `AC_DETECT` = 1; `btn.power` alterna carga somente com
  `AC_DETECT` = 0 — zero latch residual após soltar `btn.test`.
- **SC-004**: Com `AC_DETECT` = 1 e VBAT ≤ 5.4V, lâmpadas OFF fora de teste momentâneo;
  UART heartbeat continua.
- **SC-007**, **SC-008**: **N/A nesta fase** — pânico (US4) fora de escopo de implementação.
- **SC-005**: Após mudança de modo ou faixa de bateria, telemetria reflete o novo
  estado em até 60 segundos em 95% dos eventos de teste.
- **SC-006**: Nenhum comando remoto recebido altera o estado das lâmpadas ou
  indicadores durante testes de penetração de downlink.
- **SC-007**: ~~Pânico~~ N/A (AC-only).
- **SC-008**: ~~Pânico bit2~~ N/A (AC-only).
- **SC-009**: Com AC ligado em J1 e bateria instalada, técnico identifica modo
  rede em ≤ 1 s pelo monitor serial **e** pelo LED de status (mínimo 10 ciclos).
- **SC-010**: Com AC ligado e **sem** bateria em J3, técnico **nunca** vê
  `batt=charged` após 2 s de estabilização (mínimo 10 ciclos).
- **SC-011**: 100% das combinações `led=XYZ` no UART correspondem ao estado
  visual dos três LEDs em bancada (matriz QS documentada em quickstart).
- **SC-012**: Tensões `mains_mv` e `vbat_mv` no UART ficam dentro de ±10% das
  medições com multímetro nos pontos de teste do hardware (após calibração de
  bancada).
- **SC-013**: Com monitor serial aberto por ≥ 30 s em operação estável, heartbeat
  UART MUST aparecer pelo menos a cada 2 s (FR-033); ao remover AC de J1, `mode=battery`
  e transição de LEDs MUST ocorrer em até 2 s; `btn.test` MUST responder em ≤ 100 ms (debounce).
- **SC-014**: Zero resets não solicitados (`iwdg`/`bor`/`wdg`) em **30 min** de soak
  em AC com monitor serial (mínimo 3 execuções QS-25).
- **SC-015**: Imagem release: firmware MUST caber em `text ≤ 30 KB` e `bss ≤ 5 KB`
  (medido em build CI).
- **SC-016**: Após primeiro TX LoRa pós-boot (~60 s), gateway MUST receber ≥ 1 frame
  válido em 95 % das execuções QS-25.

## Assumptions

- Hardware de referência: luminária dp-lumen KiCad rev v0.0.1 com bateria UP645
  SEG (chumbo-ácido 6V 4.5Ah) e duas lâmpadas principais de 6V.
- Mapeamento lógico para hardware documentado na constituição **v2.4.0**.
- `led.load`: modo AC = proxy de carregamento; modo bateria = bateria carregada.
  `led.battery` em ambos os modos.
- **Deep sleep removido** (decisão 2026-06-25): não aplicável.
- Telemetria LoRa incluída; comandos remotos excluídos.
- **Pânico (US4)**: fora de escopo nesta variante.
- Telemetria usa **LoRa P2P cru** (não LoRaWAN), compatível com o gateway
  `ra08h-dp-comm` (mesmos parâmetros de rádio e framing checksum + `crypt`).
- `product_id = 4` é **provisório** (ainda não definido); não há identificador único
  por dispositivo nesta versão.
- Porcentagem da bateria derivada de VBAT por mapeamento linear (5.4 V = 0 %,
  6.7 V = 100 %), aproximação aceita para monitoramento de frota.
- Intervalo de heartbeat de telemetria: 15 minutos quando não há mudança de estado.
- Instaladores e técnicos de manutenção são os usuários primários dos botões de
  teste e power; operadores de frota são consumidores da telemetria.
- AC conectado em **J1** conforme hardware dp-lumen (não apenas alimentação USB
  do módulo RA-08H para programação).
- Bateria ausente pode aparecer como tensão flutuante **ou** acoplada pelo
  circuito de carga sem pack — a spec exige comportamento seguro; limiares exatos
  de `absent` são calibrados em bancada (ver `research.md` §9 e §19). Com rede
  presente, leituras de `bateria_mv` entre ~6,0 V e ~7,2 V sem pack instalado
  MUST ser tratadas como `absent` (não como `normal`/`charged`).
- Divisores ADC 10k/1k em IO8/IO11 conforme constituição; calibração fina é
  tarefa de bancada, não mudança de pinagem.
- **Validação de bancada (2026-06-25)**: com ADC calibrado, `vbat_mv` ~7.4 V alinha
  com J3 (~6.9 V) em **IO8** e `mains_mv` ~11.3 V alinha com rail +12V em **IO11**
  (constituição). Leituras iniciais sem calibração pareciam invertidas; troca
  temporária IO8/IO11 foi **revertida** após log com `mains_mv=7381`/`vbat_mv=11253`.
- Tensão em J1 (rede AC, ex. 127–130 V) **não** aparece no UART; `mains_mv` é
  o rail +12V após retificação (~11–13 V em operação normal).
- **FR-036 (2026-06-25)**: modo AC/bateria usa `rail_mv` (IO11) avaliado a cada 1 s;
  `battery_j3_mv` (IO8) a cada 50 ms. UART: `mains_mv` = rail IO11, `vbat_mv` = J3 IO8.

### Conflitos e justificativas (registro obrigatório — AGENTS.md)

- **`btn.test` momentâneo (era toggle)**: a constituição v2.0.0 e o código atual
  (`components/domain/sm_luminaria.c`, `components/domain/politica_botao.c`)
  definiam `btn.test` como toggle com latch (`test_session`). Decisão de produto:
  `btn.test` passa a ser **momentâneo** (carga ON apenas enquanto pressionado).
  Constituição emendada para **v2.1.0** antes da implementação. Conflitos de
  código a resolver em `/speckit-implement` (não nesta fase de spec):
  - `components/domain/sm_luminaria.h`: adicionar entrada de **nível**
    `botao_teste_mantido` (a entrada `botao_teste_pressionado` por borda não cobre momentâneo).
  - `components/domain/sm_luminaria.c`: substituir toggle/`test_session` por
    acionamento momentâneo; ajustar `atualizar_indicadores` para `led_carga` carregada
    em qualquer modo.
  - `components/domain/politica_botao.c`: revisar semântica de TESTE para o modelo
    momentâneo.
  - `components/diag/diag_uart.c` e telemetria (`carga_ligada`): refletir carga
    momentânea durante o teste.
- **`led.load` em modo bateria**: a constituição v2.0.0 sugeria `led.load`
  desligado em bateria; decisão de produto mantém a semântica de "carregada" em
  ambos os modos (emendado na v2.1.0).
- **Mapeamento ADC IO8/IO11**: constituição IO8=VBAT, IO11=+12V confirmado em
  bancada com ADC calibrado (`vbat_mv`~7.4V, `mains_mv`~11.3V). Troca 11/8
  aplicada por engano após leituras ruidosas iniciais — revertida; causa raiz
  foi calibração ADC + glitches zero, não pinagem invertida.

### Futuro (fora do escopo desta versão)

- **Sequências de LED para diagnóstico de erro**: previstas para identificar
  condições de falha (ex.: bateria ausente, falha de ADC, falha de rádio) por
  padrões de pisca nos indicadores. Requisitos detalhados (mapeamento erro →
  padrão, prioridade vs. indicadores normais) serão definidos em feature futura.

## Out of Scope

- Comandos remotos LoRa (downlink de controle de lâmpadas ou configuração).
- LoRaWAN (join, chaves, network server) — esta versão usa LoRa P2P cru.
- Identificador único por dispositivo na telemetria (apenas `product_id` nesta versão).
- Controle do circuito carregador analógico (LM317 / VIPer22).
