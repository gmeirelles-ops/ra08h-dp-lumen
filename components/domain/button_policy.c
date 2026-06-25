#include "button_policy.h"

btn_action_t button_policy_eval(btn_source_t fonte, bool mains_present,
                                    bool bateria_critica)
{
    if (fonte == BTN_SOURCE_POWER) {
        if (mains_present || bateria_critica) {
            return BTN_ACTION_IGNORE;
        }
        return BTN_ACTION_ACCEPT;
    }

    if (fonte == BTN_SOURCE_TEST) {
        return mains_present ? BTN_ACTION_ACCEPT : BTN_ACTION_IGNORE;
    }

    return BTN_ACTION_IGNORE;
}
