#ifndef BUTTON_POLICY_H
#define BUTTON_POLICY_H

#include <stdbool.h>

typedef enum {
    BTN_SOURCE_POWER,
    BTN_SOURCE_TEST,
} btn_source_t;

typedef enum {
    BTN_ACTION_IGNORE,
    BTN_ACTION_ACCEPT,
} btn_action_t;

btn_action_t button_policy_eval(btn_source_t fonte, bool mains_present,
                                    bool bateria_critica);

#endif
