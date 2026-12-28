#include "turn.h"

static TurnEvent finish(Turn *t, TurnEvent how)
{
    *t = (Turn){0};
    return how;
}

void turn_open(Turn *t, int ms)
{
    if (!t->listening) *t = (Turn){.open_ms = ms};
}

TurnEvent turn_press(Turn *t)
{
    *t = (Turn){.listening = true, .broken = true};  // no wake word whose end could be taken for speech
    return TURN_PRESSED;
}

TurnEvent turn_step(Turn *t, bool wake, bool speech, bool can_wake, int step_ms)
{
    if (wake && can_wake && (!t->listening || t->answer)) {
        *t = (Turn){.listening = true};
        return TURN_WOKEN;
    }
    if (!t->listening) {
        if (t->open_ms <= 0) return TURN_NONE;
        t->open_ms -= step_ms;
        t->speech_ms = speech ? t->speech_ms + step_ms : 0;
        if (t->speech_ms >= TURN_SPEECH_MS) {
            *t = (Turn){.listening = true, .answer = true, .broken = true, .speech_ms = t->speech_ms};
            return TURN_ANSWER;
        }
        return t->open_ms <= 0 && !speech ? finish(t, TURN_SHUT) : (t->open_ms = t->open_ms > 0 ? t->open_ms : step_ms, TURN_NONE);
    }

    if (!t->speech_ms) t->began_ms = t->since_wake_ms;
    t->since_wake_ms += step_ms;
    if (speech) {
        t->quiet_ms = 0;
        if (t->broken || t->since_wake_ms > TURN_WAKE_TAIL_MS) t->speech_ms += step_ms;
    } else {
        t->quiet_ms += step_ms;
        t->broken = true;
    }
    const bool said_something = t->speech_ms >= TURN_SPEECH_MS;

    // Too long: a try first, so that there is an answer to take, and the end in the next step.
    const bool too_long = t->since_wake_ms >= TURN_LONGEST_MS;
    if (t->trying) {
        if (too_long || t->quiet_ms >= TURN_END_MS) return finish(t, TURN_ENDED);
        if (!speech) return TURN_NONE;
        t->trying = false;
        return TURN_RESUMED;
    }
    if (said_something && (too_long || t->quiet_ms >= TURN_PAUSE_MS)) {
        t->trying = true;
        return TURN_TRY;
    }
    if (!said_something && t->quiet_ms >= TURN_END_MS) t->speech_ms = 0;  // a cough: start counting again
    if (!said_something && t->since_wake_ms >= TURN_NOTHING_MS) return finish(t, TURN_NOTHING);
    return TURN_NONE;
}
