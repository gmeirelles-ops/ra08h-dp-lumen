#ifndef BOARD_PINS_H
#define BOARD_PINS_H

/* Mapa de pinos RA-08H conforme constituição v2.1.0 / KiCad dp-lumen v0.0.1:
 * IO8 (ADC_IN1) = +VBAT, IO11 (ADC_IN0) = +12V sensível à rede.
 * Bancada 2026-06-25: com calibração ADC, battery_mv ~7,4V no IO8 e rede_mv ~11,3V
 * no IO11 — confirma este mapeamento. */
typedef enum {
    BOARD_GPIO_ADC_BATTERY = 8,
    BOARD_GPIO_ADC_MAINS    = 11,
    BOARD_GPIO_BTN_TEST   = 9,
    BOARD_GPIO_BTN_POWER   = 15,
    BOARD_GPIO_LED_STATUS    = 4,
    BOARD_GPIO_LED_BATTERY = 5,
    BOARD_GPIO_LED_LOAD   = 7,
    BOARD_GPIO_LAMP     = 14,
} board_gpio_pin_t;

#endif
