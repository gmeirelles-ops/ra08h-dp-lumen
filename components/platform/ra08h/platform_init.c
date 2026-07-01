#include "platform_init.h"

#ifndef DP_LUMEN_PLATFORM_STUB

#include <stdbool.h>

#include "board_pins.h"
#include "tremo_adc.h"
#include "tremo_gpio.h"
#include "tremo_rcc.h"

#include "platform_uart.h"
#include "platform_watchdog.h"

#define DP_GPIO_PORT GPIOA

static float s_adc_ganho = 1.0f;
static float s_adc_dco;

#define ADC_GAIN_MIN 0.1f
#define ADC_GAIN_MAX 10.0f
#define ADC_PIN_V_MAX  1.2f

static adc_sample_chan_t pino_para_canal_adc(board_gpio_pin_t pino)
{
    if (pino == BOARD_GPIO_ADC_MAINS) {
        return ADC_SAMPLE_CHAN_1;
    }
    return ADC_SAMPLE_CHAN_2;
}

void platform_init(void)
{
    rcc_enable_oscillator(RCC_OSC_XO32K, true);

    rcc_set_adc_clk_source(RCC_ADC_CLK_SOURCE_RCO48M);
    rcc_enable_peripheral_clk(RCC_PERIPHERAL_GPIOA, true);
    rcc_enable_peripheral_clk(RCC_PERIPHERAL_GPIOB, true);
    rcc_enable_peripheral_clk(RCC_PERIPHERAL_GPIOD, true);
    rcc_enable_peripheral_clk(RCC_PERIPHERAL_ADC, true);
    rcc_enable_peripheral_clk(RCC_PERIPHERAL_UART0, true);
    rcc_enable_peripheral_clk(RCC_PERIPHERAL_PWR, true);
    rcc_enable_peripheral_clk(RCC_PERIPHERAL_RTC, true);
    rcc_enable_peripheral_clk(RCC_PERIPHERAL_LORA, true);
    rcc_enable_peripheral_clk(RCC_PERIPHERAL_SAC, true);

    platform_uart_init();
    platform_reset_reason_log();
    platform_boot_log("platform_uart");

    platform_gpio_init();
    platform_boot_log("platform_gpio");

    platform_adc_init();
    platform_boot_log("platform_adc");

    platform_boot_log("platform");
}

void platform_gpio_init(void)
{
    gpio_set_iomux(DP_GPIO_PORT, GPIO_PIN_4, 0);
    gpio_set_iomux(DP_GPIO_PORT, GPIO_PIN_5, 0);
    gpio_set_iomux(DP_GPIO_PORT, GPIO_PIN_7, 0);
    gpio_set_iomux(DP_GPIO_PORT, GPIO_PIN_9, 0);
    gpio_set_iomux(DP_GPIO_PORT, GPIO_PIN_14, 0);
    gpio_set_iomux(DP_GPIO_PORT, GPIO_PIN_15, 0);

    gpio_init(DP_GPIO_PORT, GPIO_PIN_4, GPIO_MODE_OUTPUT_PP_LOW);
    gpio_init(DP_GPIO_PORT, GPIO_PIN_5, GPIO_MODE_OUTPUT_PP_LOW);
    gpio_init(DP_GPIO_PORT, GPIO_PIN_7, GPIO_MODE_OUTPUT_PP_LOW);
    gpio_init(DP_GPIO_PORT, GPIO_PIN_14, GPIO_MODE_OUTPUT_PP_LOW);
    gpio_init(DP_GPIO_PORT, GPIO_PIN_9, GPIO_MODE_INPUT_PULL_UP);
    gpio_init(DP_GPIO_PORT, GPIO_PIN_15, GPIO_MODE_INPUT_PULL_UP);

    gpio_init(DP_GPIO_PORT, GPIO_PIN_8, GPIO_MODE_ANALOG);
    gpio_init(DP_GPIO_PORT, GPIO_PIN_11, GPIO_MODE_ANALOG);
}

bool platform_gpio_read(board_gpio_pin_t pino)
{
    gpio_level_t nivel = gpio_read(DP_GPIO_PORT, (uint8_t)pino);
    return nivel == GPIO_LEVEL_LOW;
}

bool platform_gpio_is_high(board_gpio_pin_t pino)
{
    gpio_level_t nivel = gpio_read(DP_GPIO_PORT, (uint8_t)pino);
    return nivel == GPIO_LEVEL_HIGH;
}

void platform_gpio_write(board_gpio_pin_t pino, bool alto)
{
    gpio_write(DP_GPIO_PORT, (uint8_t)pino,
               alto ? GPIO_LEVEL_HIGH : GPIO_LEVEL_LOW);
}

void platform_adc_init(void)
{
    adc_get_calibration_value(false, &s_adc_ganho, &s_adc_dco);

    if (s_adc_ganho < ADC_GAIN_MIN || s_adc_ganho > ADC_GAIN_MAX) {
        s_adc_ganho = 1.0f;
        s_adc_dco = 0.0f;
    }

    adc_init();
    adc_config_clock_division(20);
    adc_config_conv_mode(ADC_CONV_MODE_SINGLE);
    adc_enable(true);

    for (int i = 0; i < 4; i++) {
        (void)platform_adc_read(BOARD_GPIO_ADC_BATTERY);
        (void)platform_adc_read(BOARD_GPIO_ADC_MAINS);
    }
}

uint32_t platform_adc_counts_to_input_mv(uint16_t contagens)
{
    if (contagens == 0) {
        return 0;
    }

    float pin_v = ((1.2f / 4096.0f) * (float)contagens - s_adc_dco) / s_adc_ganho;
    if (pin_v < 0.0f) {
        pin_v = 0.0f;
    }
    if (pin_v > ADC_PIN_V_MAX) {
        pin_v = ADC_PIN_V_MAX;
    }

    return (uint32_t)(pin_v * 1000.0f);
}

uint16_t platform_adc_read(board_gpio_pin_t pino)
{
    adc_sample_chan_t canal = pino_para_canal_adc(pino);

    adc_clear_interrupt_status(ADC_ISR_EOC);
    adc_config_sample_sequence(ADC_SAMPLE_SEQ_CHAN_0, canal);
    adc_start(true);

    uint32_t timeout = 1000000U;
    while (!adc_get_interrupt_status(ADC_ISR_EOC) && timeout > 0U) {
        timeout--;
        if ((timeout & 0x3FFFu) == 0) {
            platform_watchdog_feed();
        }
    }

    uint16_t valor = 0;
    if (timeout > 0U) {
        valor = adc_get_data();
    }

    adc_clear_interrupt_status(ADC_ISR_EOC);
    adc_start(false);
    return valor;
}

#else

#include <stdbool.h>
#include <stdio.h>

#include "platform_uart.h"

void platform_init(void)
{
    platform_uart_init();
    platform_boot_log("platform_uart");

    platform_gpio_init();
    platform_boot_log("platform_gpio");

    platform_boot_log("platform");
}

void platform_gpio_init(void)
{
}

bool platform_gpio_read(board_gpio_pin_t pino)
{
    (void)pino;
    return false;
}

bool platform_gpio_is_high(board_gpio_pin_t pino)
{
    (void)pino;
    return false;
}

void platform_gpio_write(board_gpio_pin_t pino, bool alto)
{
    (void)pino;
    (void)alto;
}

void platform_adc_init(void)
{
}

uint16_t platform_adc_read(board_gpio_pin_t pino)
{
    (void)pino;
    return 0;
}

uint32_t platform_adc_counts_to_input_mv(uint16_t contagens)
{
    if (contagens == 0) {
        return 0;
    }
    uint32_t pin_mv = ((uint32_t)contagens * 3300U) / 4095U;
    return pin_mv;
}

#endif
