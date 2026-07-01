#include "lora_radio.h"

#define LORA_TX_TAM_MAX             16
#define LORA_TX_WATCHDOG_OCUPADO_MS 3000

#ifndef DP_LUMEN_PLATFORM_STUB

#include <string.h>

#include "lora_config.h"
#include "platform_tick.h"
#include "platform_watchdog.h"
#include "timer.h"
#include "radio.h"
#include "rtc-board.h"

#define LORA_RF_FREQUENCIA         LORA_RF_FREQUENCY_HZ
/* Contrato: 22 dBm (telemetry-lora.md). 14 dBm em firmware até validação de PSU
 * em bancada — TX a 22 dBm causava reset por brownout (FR-042). */
#define LORA_POTENCIA_TX           14
#define LORA_LARGURA_BANDA         2
#define LORA_FATOR_ESPALHAMENTO    7
#define LORA_TAXA_CODIFICACAO      1
#define LORA_TAMANHO_PREAMBULO     8
#define LORA_PAYLOAD_TAMANHO_FIXO  false
#define LORA_INVERSAO_IQ           false
#define LORA_TIMEOUT_TX_MS         3000

static RadioEvents_t s_eventos_radio;
static volatile bool s_ocupado;
static uint32_t s_inicio_tx_ms;
static uint8_t s_buf_tx[LORA_TX_TAM_MAX];

static void radio_lora_liberar_ocupado(void)
{
    s_ocupado = false;
    s_inicio_tx_ms = 0;
}

static void radio_lora_watchdog(void)
{
    if (!s_ocupado || s_inicio_tx_ms == 0) {
        return;
    }

    if ((platform_millis() - s_inicio_tx_ms) >= LORA_TX_WATCHDOG_OCUPADO_MS) {
        radio_lora_liberar_ocupado();
    }
}

static void ao_tx_concluido(void)
{
    radio_lora_liberar_ocupado();
}

static void ao_tx_timeout(void)
{
    radio_lora_liberar_ocupado();
}

static void ao_rx_concluido(uint8_t *payload, uint16_t tamanho, int16_t rssi, int8_t snr)
{
    (void)payload;
    (void)tamanho;
    (void)rssi;
    (void)snr;
}

static void ao_rx_timeout(void)
{
}

static void ao_rx_erro(void)
{
}

void lora_radio_init(void)
{
    radio_lora_liberar_ocupado();

    RtcInit();

    s_eventos_radio.TxDone = ao_tx_concluido;
    s_eventos_radio.TxTimeout = ao_tx_timeout;
    s_eventos_radio.RxDone = ao_rx_concluido;
    s_eventos_radio.RxTimeout = ao_rx_timeout;
    s_eventos_radio.RxError = ao_rx_erro;

    Radio.Init(&s_eventos_radio);
    Radio.SetChannel(LORA_RF_FREQUENCIA);
    Radio.SetTxConfig(MODEM_LORA, LORA_POTENCIA_TX, 0, LORA_LARGURA_BANDA,
                      LORA_FATOR_ESPALHAMENTO, LORA_TAXA_CODIFICACAO,
                      LORA_TAMANHO_PREAMBULO, LORA_PAYLOAD_TAMANHO_FIXO,
                      true, 0, 0, LORA_INVERSAO_IQ, LORA_TIMEOUT_TX_MS);
}

bool lora_radio_send(const uint8_t *frame, size_t tamanho)
{
    if (frame == NULL || tamanho == 0 || tamanho > LORA_TX_TAM_MAX) {
        return false;
    }
    if (s_ocupado) {
        return false;
    }

    memcpy(s_buf_tx, frame, tamanho);
    s_ocupado = true;
    s_inicio_tx_ms = platform_millis();
    platform_watchdog_feed();
    Radio.Send(s_buf_tx, (uint8_t)tamanho);
    platform_watchdog_feed();
    return true;
}

void lora_radio_process(void)
{
    platform_watchdog_feed();
    Radio.IrqProcess();
    radio_lora_watchdog();
    platform_watchdog_feed();
}

bool lora_radio_busy(void)
{
    radio_lora_watchdog();
    return s_ocupado;
}

#else

#include "platform_tick.h"

void lora_radio_init(void)
{
}

static bool s_stub_ocupado;
static uint32_t s_stub_inicio_tx_ms;

bool lora_radio_send(const uint8_t *frame, size_t tamanho)
{
    (void)frame;
    (void)tamanho;
    s_stub_ocupado = true;
    s_stub_inicio_tx_ms = platform_millis();
    return true;
}

void lora_radio_process(void)
{
}

bool lora_radio_busy(void)
{
    if (!s_stub_ocupado) {
        return false;
    }

    if ((platform_millis() - s_stub_inicio_tx_ms) >= LORA_TX_WATCHDOG_OCUPADO_MS) {
        s_stub_ocupado = false;
        s_stub_inicio_tx_ms = 0;
        return false;
    }

    return true;
}

#endif
