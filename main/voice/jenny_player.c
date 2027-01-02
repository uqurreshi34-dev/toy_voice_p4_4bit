// jenny_player.h: one buffer for the whole sentence (PSRAM), written by the voice code from the front
// and read by the player task from behind. The task blocks in the I2S driver while the speaker plays,
// so it costs almost no CPU, and it runs above the voice code so the speaker is always fed in time.
#include "jenny_player.h"

#include <limits.h>
#include <math.h>
#include <stdatomic.h>
#include <string.h>
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "room.h"
#include "sound.h"

static const char *TAG = "player";

#define MOST_SECONDS 60          // the longest speech
#define BLOCK 512                // samples per write to the speaker (32 ms)
#define TASK_STACK 4096
#define TASK_PRIORITY (configMAX_PRIORITIES - 2)

static int16_t *s_pcm;
static int s_capacity;
static atomic_int s_written, s_played;
static atomic_bool s_done = true, s_stop;
static SemaphoreHandle_t s_more, s_finished;
static TaskHandle_t s_task;
static int64_t s_start_us, s_head_start_us, s_first_ready_us;
static jenny_player_stats_t s_stats;

static void player_task(void *unused)
{
    (void)unused;
    for (;;) {
        if (atomic_load(&s_stop)) break;
        const int played = atomic_load(&s_played);
        const int written = atomic_load(&s_written);
        if (played == 0 && written > 0) {
            // Her first audio is ready: hold it for the head start before the speaker begins, and in any case until the
            // amplifier is awake, or her first letter is lost.
            const int64_t now = esp_timer_get_time();
            if (!s_first_ready_us) s_first_ready_us = now;
            const int64_t start = atomic_load(&s_done) ? 0 : s_first_ready_us + s_head_start_us - now, awake = sound_amplifier_wakes_us();
            const int64_t left = start > awake ? start : awake;
            if (left > 0) {
                vTaskDelay(pdMS_TO_TICKS(left / 1000 > 10 ? 10 : (left / 1000 > 0 ? left / 1000 : 1)));
                continue;
            }
        }
        if (played < written) {
            const int n = written - played < BLOCK ? written - played : BLOCK;
            if (played == 0) s_stats.first_sound_us = esp_timer_get_time() - s_start_us;
            sound_say(&s_pcm[played], (size_t)n);
            atomic_store(&s_played, played + n);
            continue;
        }
        if (atomic_load(&s_done)) break;
        // Caught up with the voice: wait for more (only an underrun once she has started).
        const int64_t t0 = esp_timer_get_time();
        xSemaphoreTake(s_more, pdMS_TO_TICKS(100));
        if (played > 0 && !atomic_load(&s_done) && atomic_load(&s_written) == played) {
            s_stats.underruns++;
            s_stats.waited_us += esp_timer_get_time() - t0;
        }
    }
    xSemaphoreGive(s_finished);
    vTaskDelete(NULL);
}

esp_err_t jenny_player_init(void)
{
    s_capacity = MOST_SECONDS * SOUND_RATE;
    s_pcm = room_take(ROOM_SPEECH, sizeof(int16_t) * s_capacity);
    return s_pcm ? ESP_OK : ESP_ERR_NO_MEM;
}

void jenny_player_head_start(int64_t us) { s_head_start_us = us > 0 ? us : 0; }

int jenny_player_lead_ms(void)
{
    if (atomic_load(&s_done) || atomic_load(&s_stop)) return INT_MAX;
    const int played = atomic_load(&s_played);
    return played ? (int)((atomic_load(&s_written) - played) * 1000LL / SOUND_RATE) : -1;
}

void jenny_player_stop(void)
{
    atomic_store(&s_stop, true);
    if (s_more) xSemaphoreGive(s_more);
}

esp_err_t jenny_player_start(int64_t head_start_us)
{
    if (s_task || !s_pcm) return ESP_ERR_INVALID_STATE;
    if (!s_more) s_more = xSemaphoreCreateBinary();
    if (!s_finished) s_finished = xSemaphoreCreateBinary();
    if (!s_more || !s_finished) return ESP_ERR_NO_MEM;

    memset(&s_stats, 0, sizeof s_stats);
    atomic_store(&s_written, 0);
    atomic_store(&s_played, 0);
    atomic_store(&s_stop, false);
    atomic_store(&s_done, false);
    s_start_us = esp_timer_get_time();
    s_head_start_us = head_start_us > 0 ? head_start_us : 0;
    s_first_ready_us = 0;
    if (xTaskCreate(player_task, "jenny_player", TASK_STACK, NULL, TASK_PRIORITY, &s_task) != pdPASS) {
        s_task = NULL;
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

void jenny_player_push(const float *samples, int count)
{
    int written = atomic_load(&s_written);
    if (written + count > s_capacity) {
        ESP_LOGW(TAG, "sentence longer than %d samples: the rest is not played", s_capacity);
        count = s_capacity - written;
    }
    for (int i = 0; i < count; ++i) {  // same rounding as the WAV tools
        float v = samples[i] * 32767.0f;
        v = v > 32767 ? 32767 : (v < -32768 ? -32768 : v);
        s_pcm[written + i] = (int16_t)lrintf(v);
    }
    fingerprint_add(&s_stats.made, &s_pcm[written], count);
    atomic_store(&s_written, written + count);
    xSemaphoreGive(s_more);
}

void jenny_player_finish(jenny_player_stats_t *stats)
{
    if (!s_task) return;
    atomic_store(&s_done, true);
    xSemaphoreGive(s_more);
    xSemaphoreTake(s_finished, portMAX_DELAY);
    s_task = NULL;
    s_stats.samples = atomic_load(&s_played);
    if (stats) *stats = s_stats;
}

const int16_t *jenny_player_pcm(int *count)
{
    if (count) *count = atomic_load(&s_written);
    return s_pcm;
}
