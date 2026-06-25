#include <stdio.h>
#include <stdlib.h>

#include "button_policy.h"

#define ASSERT(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "FALHA %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        exit(1); \
    } \
} while (0)

int main(void)
{
    ASSERT(button_policy_eval(BTN_SOURCE_TEST, true, false) == BTN_ACTION_ACCEPT);
    ASSERT(button_policy_eval(BTN_SOURCE_TEST, false, false) == BTN_ACTION_IGNORE);
    ASSERT(button_policy_eval(BTN_SOURCE_POWER, false, false) == BTN_ACTION_ACCEPT);
    ASSERT(button_policy_eval(BTN_SOURCE_POWER, true, false) == BTN_ACTION_IGNORE);
    ASSERT(button_policy_eval(BTN_SOURCE_POWER, false, true) == BTN_ACTION_IGNORE);
    ASSERT(button_policy_eval(BTN_SOURCE_TEST, true, true) == BTN_ACTION_ACCEPT);

    printf("test_button_policy: OK\n");
    return 0;
}
