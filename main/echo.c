#include "echo.h"
#include <stddef.h>
#include "speex/speex_echo.h"

#define STEP_MS 30   // one block of the wake word model; steps of half this take twice the work
#define TAIL_MS 30   // how long her voice rings on, as far as it matters: on the board's own recording longer did no better

static SpeexEchoState *echo;
static int step;

bool echo_start(int rate)
{
    echo_stop();
    step = rate * STEP_MS / 1000;
    echo = speex_echo_state_init(step, rate * TAIL_MS / 1000);
    if (echo) speex_echo_ctl(echo, SPEEX_ECHO_SET_SAMPLING_RATE, &rate);
    return echo != NULL;
}

void echo_stop(void)
{
    if (echo) speex_echo_state_destroy(echo);
    echo = NULL;
}

int echo_step(void) { return step; }

void echo_clean(const int16_t *microphone, const int16_t *played, int16_t *clean, int count)
{
    for (int at = 0; at + step <= count; at += step) speex_echo_cancellation(echo, microphone + at, played + at, clean + at);
}
