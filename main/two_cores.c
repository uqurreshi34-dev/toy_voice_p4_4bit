// Running one piece of work on both of the ESP32-P4's cores (see two_cores.h).
#include "two_cores.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

// Enough for fast_conv.c's 4 KB weight buffer and the int8 kernel's own stack use.
#define HELPER_STACK_BYTES 16384

static TaskHandle_t helper;
static TaskHandle_t caller;
static two_cores_fn job_fn;
static void *job_arg;

static void helper_task(void *unused)
{
    (void)unused;
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        job_fn(job_arg, 1);
        xTaskNotifyGive(caller);
    }
}

static int start_helper(void)
{
    if (helper) return 1;
    // Same priority as the caller, pinned to core 1, so it never runs on the core that asks.
    UBaseType_t priority = uxTaskPriorityGet(NULL);
    return xTaskCreatePinnedToCore(helper_task, "core1_helper", HELPER_STACK_BYTES, NULL, priority,
                                   &helper, 1) == pdPASS;
}

void two_cores_run(two_cores_fn fn, void *arg)
{
    // From core 1 itself, or if the helper could not start, do both halves here.
    if (xPortGetCoreID() != 0 || !start_helper()) {
        fn(arg, 0);
        fn(arg, 1);
        return;
    }

    caller = xTaskGetCurrentTaskHandle();
    job_fn = fn;
    job_arg = arg;
    xTaskNotifyGive(helper);
    fn(arg, 0);
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
}
