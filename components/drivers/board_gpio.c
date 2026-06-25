#include "board_gpio.h"

#include "platform_init.h"

#ifdef DP_LUMEN_PLATFORM_STUB
static bool s_lampada;
static bool s_led_rede;
static bool s_led_bateria;
static bool s_led_carga;
static bool s_botao_power;
static bool s_botao_teste;
#endif

void board_gpio_init(void)
{
#ifdef DP_LUMEN_PLATFORM_STUB
    s_lampada = false;
    s_led_rede = false;
    s_led_bateria = false;
    s_led_carga = false;
    s_botao_power = false;
    s_botao_teste = false;
#else
    platform_gpio_init();
#endif
}

bool board_gpio_read_btn_power(void)
{
#ifdef DP_LUMEN_PLATFORM_STUB
    return s_botao_power;
#else
    return platform_gpio_read(BOARD_GPIO_BTN_POWER);
#endif
}

bool board_gpio_read_btn_test(void)
{
#ifdef DP_LUMEN_PLATFORM_STUB
    return s_botao_teste;
#else
    return platform_gpio_read(BOARD_GPIO_BTN_TEST);
#endif
}

void board_gpio_set_lamp(bool ligada)
{
#ifdef DP_LUMEN_PLATFORM_STUB
    s_lampada = ligada;
#else
    platform_gpio_write(BOARD_GPIO_LAMP, ligada);
#endif
}

void board_gpio_set_led_status(bool ligado)
{
#ifdef DP_LUMEN_PLATFORM_STUB
    s_led_rede = ligado;
#else
    platform_gpio_write(BOARD_GPIO_LED_STATUS, ligado);
#endif
}

void board_gpio_set_led_battery(bool ligado)
{
#ifdef DP_LUMEN_PLATFORM_STUB
    s_led_bateria = ligado;
#else
    platform_gpio_write(BOARD_GPIO_LED_BATTERY, ligado);
#endif
}

void board_gpio_set_led_load(bool ligado)
{
#ifdef DP_LUMEN_PLATFORM_STUB
    s_led_carga = ligado;
#else
    platform_gpio_write(BOARD_GPIO_LED_LOAD, ligado);
#endif
}
