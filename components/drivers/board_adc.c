#include "board_adc.h"

#include <stddef.h>

#include "board_pins.h"
#include "platform_init.h"
#include "platform_tick.h"

#define REDE_POLLS_ESTAVEIS 3

static uint32_t s_bateria_filtrada_mv;
static bool s_bateria_filtrada_pronta;

static bool battery_mv_valid(uint32_t mv)
{
    return mv >= BOARD_ADC_BATTERY_VALID_MIN_MV &&
           mv <= BOARD_ADC_BATTERY_VALID_MAX_MV;
}

bool board_adc_battery_mv_valid(uint32_t battery_mv)
{
    return battery_mv_valid(battery_mv);
}

static uint32_t filtrar_battery_mv(uint32_t bruto)
{
    if (!battery_mv_valid(bruto)) {
        if (s_bateria_filtrada_pronta) {
            return s_bateria_filtrada_mv;
        }
        return 0;
    }

    if (!s_bateria_filtrada_pronta) {
        s_bateria_filtrada_mv = bruto;
        s_bateria_filtrada_pronta = true;
        return bruto;
    }

    s_bateria_filtrada_mv = ((s_bateria_filtrada_mv * 7u) + bruto) / 8u;
    return s_bateria_filtrada_mv;
}

typedef struct {
    bool presente;
    uint8_t contagem_estavel;
    bool candidato_presente;
} filtro_rede_t;

static filtro_rede_t s_filtro_rede;
static uint32_t s_ultimo_poll_rede_ms;
static bool s_poll_rede_forcado;
static bool s_rede_ja_pollada;
static uint32_t s_trilho_mv_em_cache;
static bool s_mains_present_em_cache;
static bool s_ultima_amostra_poll_rede;

#ifdef DP_LUMEN_PLATFORM_STUB
static uint32_t s_stub_battery_mv = 7000;
static uint32_t s_stub_rede_mv = 12000;
#endif

static uint32_t contagens_para_mv_entrada(uint16_t contagens)
{
#ifdef DP_LUMEN_PLATFORM_STUB
    uint32_t adc_mv = ((uint32_t)contagens * BOARD_ADC_VREF_MV) / 4095;
    return adc_mv * BOARD_ADC_DIVIDER_RATIO;
#else
    return platform_adc_counts_to_input_mv(contagens) * BOARD_ADC_DIVIDER_RATIO;
#endif
}

static uint16_t ler_canal_media(board_gpio_pin_t pino)
{
    uint32_t soma = 0;
    unsigned validas = 0;

    for (int i = 0; i < BOARD_ADC_SAMPLES; i++) {
#ifdef DP_LUMEN_PLATFORM_STUB
        (void)pino;
        if (pino == BOARD_GPIO_ADC_BATTERY) {
            soma += (s_stub_battery_mv / BOARD_ADC_DIVIDER_RATIO) * 4095 / BOARD_ADC_VREF_MV;
        } else {
            soma += (s_stub_rede_mv / BOARD_ADC_DIVIDER_RATIO) * 4095 / BOARD_ADC_VREF_MV;
        }
        validas++;
#else
        uint16_t amostra = platform_adc_read(pino);
        if (amostra == 0) {
            continue;
        }
        soma += amostra;
        validas++;
#endif
    }

    if (validas == 0) {
        return 0;
    }

    return (uint16_t)(soma / validas);
}

static uint32_t ler_battery_mv_bruto(void)
{
    uint16_t contagens = ler_canal_media(BOARD_GPIO_ADC_BATTERY);
    return contagens_para_mv_entrada(contagens);
}

static uint32_t ler_rede_mv_bruto(void)
{
    uint16_t contagens = ler_canal_media(BOARD_GPIO_ADC_MAINS);
    return contagens_para_mv_entrada(contagens);
}

static void atualizar_filtro_rede(uint32_t trilho_mv)
{
    bool candidato;

    if (trilho_mv < BOARD_ADC_MIN_VALID_MV) {
        candidato = false;
    } else if (s_filtro_rede.presente) {
        candidato = trilho_mv > BOARD_ADC_MAINS_EXIT_MV;
    } else {
        candidato = trilho_mv >= BOARD_ADC_MAINS_ENTRY_MV;
    }

    if (candidato == s_filtro_rede.candidato_presente) {
        if (s_filtro_rede.contagem_estavel < REDE_POLLS_ESTAVEIS) {
            s_filtro_rede.contagem_estavel++;
        }
    } else {
        s_filtro_rede.candidato_presente = candidato;
        s_filtro_rede.contagem_estavel = 1;
    }

    if (s_filtro_rede.contagem_estavel >= REDE_POLLS_ESTAVEIS) {
        s_filtro_rede.presente = candidato;
    }
}

static bool poll_rede_devido(void)
{
    if (s_poll_rede_forcado || !s_rede_ja_pollada) {
        return true;
    }

    return (platform_millis() - s_ultimo_poll_rede_ms) >= BOARD_ADC_MAINS_POLL_MS;
}

static void preencher_campos_bateria(board_adc_readings_t *out, uint32_t io8_bateria)
{
    uint32_t filtrada = filtrar_battery_mv(io8_bateria);

    out->vbat_j3_mv = io8_bateria;
    out->battery_mv = filtrada;
}

static void poll_campos_rede(board_adc_readings_t *out)
{
    uint32_t io11_trilho = ler_rede_mv_bruto();

    atualizar_filtro_rede(io11_trilho);
    s_trilho_mv_em_cache = io11_trilho;
    s_mains_present_em_cache = s_filtro_rede.presente;
    s_ultimo_poll_rede_ms = platform_millis();
    s_rede_ja_pollada = true;
    s_poll_rede_forcado = false;

    out->mains_mv = io11_trilho;
    out->mains_present = s_mains_present_em_cache;
    out->mains_sense_mv = io11_trilho;
}

static void aplicar_rede_em_cache(board_adc_readings_t *out)
{
    out->mains_mv = s_trilho_mv_em_cache;
    out->mains_present = s_mains_present_em_cache;
    out->mains_sense_mv = s_trilho_mv_em_cache;
}

void board_adc_init(void)
{
    s_filtro_rede.presente = false;
    s_filtro_rede.contagem_estavel = 0;
    s_filtro_rede.candidato_presente = false;
    s_ultimo_poll_rede_ms = 0;
    s_poll_rede_forcado = false;
    s_rede_ja_pollada = false;
    s_trilho_mv_em_cache = 0;
    s_mains_present_em_cache = false;
    s_bateria_filtrada_pronta = false;
    s_bateria_filtrada_mv = 0;

#ifndef DP_LUMEN_PLATFORM_STUB
    platform_adc_init();
#endif
}

void board_adc_boot_warmup(board_adc_readings_t *out)
{
    if (out == NULL) {
        return;
    }

    for (unsigned i = 0; i < REDE_POLLS_ESTAVEIS; i++) {
        board_adc_force_mains_poll();
        board_adc_sample(out);
        platform_tick_wait();
    }

    for (unsigned i = 0; i < 2; i++) {
        board_adc_sample(out);
        platform_tick_wait();
    }
}

void board_adc_force_mains_poll(void)
{
    s_poll_rede_forcado = true;
}

void board_adc_sample(board_adc_readings_t *out)
{
    if (out == NULL) {
        return;
    }

    s_ultima_amostra_poll_rede = false;

    uint32_t io8_bateria = ler_battery_mv_bruto();
    preencher_campos_bateria(out, io8_bateria);

    if (poll_rede_devido()) {
        poll_campos_rede(out);
        s_ultima_amostra_poll_rede = true;
    } else {
        aplicar_rede_em_cache(out);
    }
}

bool board_adc_last_sample_updated_mains(void)
{
    return s_ultima_amostra_poll_rede;
}

uint32_t board_adc_read_battery_mv(void)
{
    return ler_battery_mv_bruto();
}

uint32_t board_adc_read_mains_mv(void)
{
    return ler_rede_mv_bruto();
}

bool board_adc_mains_present(void)
{
    board_adc_readings_t adc;
    board_adc_force_mains_poll();
    board_adc_sample(&adc);
    return adc.mains_present;
}

#ifdef DP_LUMEN_PLATFORM_STUB
void board_adc_stub_set_battery_mv(uint32_t mv)
{
    s_stub_battery_mv = mv;
}

void board_adc_stub_set_mains_mv(uint32_t mv)
{
    s_stub_rede_mv = mv;
}
#endif
