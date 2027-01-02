// The toy listening and thinking on the ESP32-P4: waits for the wake word or the talk button, keeps what is said after it, starts working
// the words out at the first pause, and answers once the child has finished. No PC, no network.
//
// Two tasks. "hearing" (core 1, first in line) takes the sound, runs the two small models and decides whose turn it
// is (turn.c). The main task (core 0, with help from core 1) is the ear. They meet in a queue.
#include <inttypes.h>
#include <math.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "begin.h"
#include "button.h"
#include "ear_listen.h"
#include "ear_memory.h"
#include "ear_tables.h"
#include "ear_weights.h"  // sizes, and ear_body.h
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "fingerprint.h"
#include "hearing.h"
#include "near.h"
#include "news.h"
#include "overhear.h"
#include "room.h"
#include "sound.h"
#include "thinking.h"
#include "turn.h"
#include "two_cores.h"
#include "update_mode.h"
#include "voice.h"
#include "wake_cut.h"

#define PER_MS (HEARING_RATE / 1000)
#define BEFORE_SPEECH_MS 1000 // speech is noticed late: where the ear starts. 360 children's sentences: as many right as with all of the silence
#define BEFORE_PRESS_MS 200   // some start to speak while they press
#define BEFORE_ANSWER_MS 1000  // that someone speaks is noticed later than the wake word
#define TOO_QUIET 25         // an answer below this many percent of the wake word's loudness comes from further away
#define MAX_BLOCK 1024
#define CATCH_UP 3            // blocks heard while she speaks that may be worked through for each one that comes in
#define HEARING_PRIORITY 10
#define HEARING_STACK 8192
#define NOT_YET (-1)
#define LEAVE_FAST (16 * 1024)      // fast memory not to be used up
#define LISTENING_MOST 50.0         // more of a core than this, and the listening is not healthy
#define SOMEBODY_MS 1200      // once somebody seems to speak over her, the wake word model works for at least this long
#define SOMEBODY_BEFORE_MS 300  // and starts this much earlier
#define AFTER_SPEECH_MS 300   // the room goes on ringing for a moment after she has spoken
#define TEST_WAIT_MS 15000  // a round of the long test has failed if nothing happens for this long
// The tests play a recording in a room that is as quiet as a real one: up to this much noise in every sample. In perfect
// digital silence the wake word model is unsure of this computer voice: it heard 76 of 120, and with this 120 of 120.
#define TEST_ROOM_NOISE 60
#define TEST_ECHO 16             // her voice in the microphone is about this much softer than what the speaker is given
#define TEST_OVER_FIRST_MS 1000  // the long test talks over her this long after she begins, and each time a step later
#define TEST_OVER_STEP_MS 2300
#define TEST_OVER_MOST_MS 14000
#define VOICE_ROUNDS 8           // the voice test says each of her texts so often
#define PLAYED_MS 200            // what the speaker played has come back by then
#define LEVEL_EVERY_MS 10000
#define LOOK_FOR_PC_MS 1000  // this often it looks whether the PC asks for the long test
#define PREPARE_AFTER_MS 1000 // nobody has spoken for this long, and she waits for no answer: time to get her next words ready
#define HELLO_SAYS "Hello! I'm %s. I'm ready to play!"
#define LEARNED_SAYS "I learned something new! Ask me for %s."
#define LEARNED_ANYTHING "a joke or a story"
#define NOTHING_NEW_SAYS "Nothing new this time. Let's play!"
#define AHEAD_EVERY_MS 100  // while someone speaks, the work that can be done already is done this often

extern const uint8_t test_raw[] asm("_binary_selftest_raw_start"), test_raw_end[] asm("_binary_selftest_raw_end");

typedef struct {
    TurnEvent what;
    int number;        // which try this is about
    int from, samples; // where in the sound the sentence starts, and the sound so far
    int64_t quiet_at;  // when the speech stopped
    bool answer;       // it began without the wake word
    int loudness;      // of an answer, in percent of the wake word's
} Message;

static QueueHandle_t messages;
static int16_t *kept;             // what is being said: written by hearing, read by the ear up to Message.samples
static int16_t *before;           // the last moments, round and round
static int before_size, before_at, longest, block;  // in samples
static TaskHandle_t hearer;
static atomic_int kept_count;     // samples in kept
static atomic_int kept_from;      // the first one worth hearing, or NOT_YET: nobody has said anything
static atomic_int current_try;    // a try with another number is not wanted any more
static atomic_bool answering;     // the last sentence is not worked out yet
static atomic_int open_ms;        // the toy has asked something: this long for an answer to begin
static atomic_bool open_to_all;   // and even a very quiet answer counts
static atomic_bool speaking;      // she hears herself: nothing counts but the button and the wake word
static int trying;                // the ear's: the try it is working on
static int64_t until;             // when the time for an answer ends: a noise in between does not use it up
static atomic_size_t test_at;     // how far the recording has been played
static atomic_bool testing;       // the long test plays a recording instead of the microphone

static atomic_bool long_testing;  // the same with the speaker off: her voice in the microphone is made up too
static atomic_int talk_over_ms;   // in the long test: the recording talks over her in this long; TALKING: now; 0: not at all
#define TALKING 1

static Fingerprint played_print;  // of what the speaker played, as the sound chip sends it back
static atomic_bool print_it;      // the hearing task adds to it

static bool overhears;            // she can be interrupted by voice

// The next piece of the recording, or nothing when it is over, with a little noise as in a room.
static void add_recording(int16_t *sound, bool talk)
{
    const size_t bytes = block * sizeof *sound, at = atomic_load(&test_at);
    const bool more = talk && at + bytes <= (size_t)(test_raw_end - test_raw);
    static uint32_t dice;
    if (at == 0) dice = 1;  // the same in every round: the same sound must give the same words
    for (int i = 0; i < block; ++i) {
        int16_t said = 0;
        if (more) memcpy(&said, test_raw + at + i * sizeof said, sizeof said);
        dice = dice * 1103515245u + 12345u;
        const int x = sound[i] + said + (int)((dice >> 16) % (2 * TEST_ROOM_NOISE + 1)) - TEST_ROOM_NOISE;
        sound[i] = (int16_t)(x > INT16_MAX ? INT16_MAX : x < INT16_MIN ? INT16_MIN : x);
    }
    if (more) atomic_store(&test_at, at + bytes);
}

// The long test while she speaks: what the microphone would hear if the speaker were on, and a child who talks over her.
static void add_child(int16_t *sound, const int16_t *played)
{
    for (int i = 0; i < block; ++i) sound[i] = played[i] / TEST_ECHO;
    int left = atomic_load(&talk_over_ms);
    if (left > TALKING && voice_begun()) {
        left -= block / PER_MS;
        if (left <= TALKING) {
            left = TALKING;
            atomic_store(&test_at, 0);
        }
        atomic_store(&talk_over_ms, left);
    }
    add_recording(sound, left == TALKING);
}

// played: what the speaker played meanwhile. The recording of the tests stands still while she answers.
static bool next_block(int16_t *sound, int16_t *played)
{
    if (!atomic_load(&testing) || (overhears && atomic_load(&speaking))) {
        if (sound_hear_both(sound, played, block) != ESP_OK) return false;
        if (atomic_load(&print_it)) fingerprint_add(&played_print, played, block);
        if (atomic_load(&long_testing)) add_child(sound, played);
        return true;
    }
    memset(played, 0, block * sizeof *played);
    memset(sound, 0, block * sizeof *sound);
    vTaskDelay(pdMS_TO_TICKS(block / PER_MS));  // at the speed of speech
    add_recording(sound, true);
    return true;
}

static void keep(const int16_t *sound, bool listening)
{
    if (listening) {
        const int count = atomic_load(&kept_count), room = longest - count, n = block < room ? block : room;
        memcpy(kept + count, sound, n * sizeof *sound);
        atomic_store(&kept_count, count + n);
    }
    // Also while listening: the wake word may come in the middle of an answer, and starts from here.
    for (int i = 0; i < block; ++i) {
        before[before_at] = sound[i];
        before_at = (before_at + 1) % before_size;
    }
}

// The silence before a sentence is left out: it takes as long to work through as speech. noticed: the sample at which
// speech was. After the wake word (pause: its end, else 0) the ear starts there at the earliest; without a real pause
// (whole) it gets the wake word too, because a cut that close would go through the first word: unless the sound itself
// shows the gap between the two (begin.c).
static void sentence_begins(int noticed, int pause, bool whole, int room)
{
    const int before = noticed - BEFORE_SPEECH_MS * PER_MS, safe = whole ? 0 : before > pause ? before : pause;
    const int gap = pause ? begin_after_wake(kept, atomic_load(&kept_count), pause, HEARING_RATE, room) : BEGIN_NONE;
    atomic_store(&kept_from, gap > safe ? gap : safe);
}

static void start_keeping(int ms)
{
    atomic_store(&kept_from, NOT_YET);
    const int n = ms * PER_MS;
    for (int i = 0; i < n; ++i) kept[i] = before[(before_at + before_size - n + i) % before_size];
    atomic_store(&kept_count, n);
}

static int level_of(const int16_t *sound)
{
    int64_t sum = 0;
    for (int i = 0; i < block; ++i) sum += (int32_t)sound[i] * sound[i];
    return (int)sqrtf((float)sum / block);
}

static void show_level(const int16_t *sound, int work_us, int wake_percent)
{
    static int64_t total, busy_us;
    static int loudest, ms, surest;
    if (wake_percent > surest) surest = wake_percent;
    for (int i = 0; i < block; ++i) {
        const int size = abs(sound[i]);
        total += size;
        if (size > loudest) loudest = size;
    }
    busy_us += work_us;
    ms += block / PER_MS;
    if (ms < LEVEL_EVERY_MS) return;
    printf("[waiting] sound level: average %d, loudest %d of 32767; closest to the wake word %d%%; listening takes %.1f%% of one core\n",
           (int)(total / (ms * PER_MS)), loudest, surest, busy_us / (ms * 10.0));
    total = busy_us = surest = loudest = ms = 0;
}

// What it took to listen while she spoke, for the log.
typedef struct {
    int64_t busy_us;
    int blocks, most_waiting, surest, wakes, worked;
    int64_t clean_us;
    int work_ms;  // the wake word model goes on for this long
    bool rested;  // and has not heard the last block
} OverHer;

static void show_over_her(OverHer *o)
{
    if (o->blocks)
        printf("[over her] listened to %.1f s of it with %.1f%% of one core (%.1f%% to take her voice out; the wake word model worked for %.1f s), at most %.1f s behind, %.1f s lost; closest to the wake word %d%%, heard %d time%s\n",
               o->blocks * hearing_step_ms() / 1e3, o->busy_us / (o->blocks * hearing_step_ms() * 10.0), o->clean_us / (o->blocks * hearing_step_ms() * 10.0), o->worked * hearing_step_ms() / 1e3, o->most_waiting * hearing_step_ms() / 1e3,
               overhear_lost() * hearing_step_ms() / 1e3, o->surest, o->wakes, o->wakes == 1 ? "" : "s");
    *o = (OverHer){0};
}

// The wake word in what is heard while she speaks. Most of the time nobody else says anything, and the model rests. But first it
// has to get rid of what it still holds from the child's question: in there is the last wake word.
static void wake_over_her(const int16_t *sound, Heard *heard, OverHer *o)
{
    static int16_t earlier[MAX_BLOCK];
    const bool fresh = hearing_is_fresh();
    if (overhear_somebody()) o->work_ms = SOMEBODY_MS;
    if (fresh && o->work_ms <= 0) {
        o->rested = true;
        return;
    }
    if (o->rested) {  // what came just before: "before" holds it, and this block as the last one
        o->rested = false;
        for (int back = SOMEBODY_BEFORE_MS * PER_MS / block; back > 0; --back) {
            for (int i = 0; i < block; ++i) earlier[i] = before[(before_at + before_size - (back + 1) * block + i) % before_size];
            hearing_feed(earlier, block, HEAR_WAKE, heard);
            ++o->worked;
            if (heard->wake) return;
        }
    }
    o->work_ms -= block / PER_MS;
    ++o->worked;
    hearing_feed(sound, block, HEAR_WAKE, heard);
}

static void forget_before(void) { memset(before, 0, before_size * sizeof *before); }

// The child has heard enough.
static void interrupt_her(void)
{
    if (!atomic_exchange(&speaking, false)) return;
    voice_stop();
    atomic_store(&answering, false);  // the words before are long worked out: the ear is free
}

static void hearing_task(void *unused)
{
    (void)unused;
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);  // it begins when everything is ready
    static int16_t sound[MAX_BLOCK], played[MAX_BLOCK];
    Turn turn = {0};
    int64_t last_speech = 0;
    static Near near, near_before;  // near_before: as it was when she began to speak
    near_start(&near, hearing_step_ms());
    OverHer over = {0};
    bool was_hers = false;  // the last block was heard while she spoke
    int may_take = 0;       // blocks from the row, before the next one from the microphone
    int block_us = 0;       // the time such a block takes, a running average
    int failures = 0, wake_voice = 1;  // how loud the wake word was: what an answer is measured against
    int before_turn = 0, wake_end = 0;  // samples kept from before the turn; the wake word ends here
    int hers_ms = 0;  // what is left of the time she can be heard herself
    bool press = false, pressed = false;  // waiting to be served; and this sentence began with the button
    for (;;) {
        bool hers = false;
        const int64_t t0 = may_take > 0 && overhear_waiting() && voice_has_time(block_us) ? esp_timer_get_time() : 0;
        if (t0) voice_disturbed(0);
        if (!t0 || !overhear_take(sound, &hers)) {
            if (!next_block(sound, played)) {
                if (++failures % 10 == 1) printf("[microphone] no sound is coming in (%d)\n", failures);
                continue;
            }
            may_take = CATCH_UP;
            if (atomic_load(&speaking)) hers_ms = AFTER_SPEECH_MS;
            const bool now_hers = hers_ms > 0;
            if (now_hers) {
                hers_ms -= block / PER_MS;
                if (button_pressed() && !atomic_load(&testing)) {
                    press = true;
                    hers_ms = 0;
                    overhear_forget();
                    interrupt_her();
                } else if (overhears && voice_begun()) {
                    overhear_put(sound, played, true);
                } else {
                    forget_before();  // what comes next is not to begin with her own voice
                }
                continue;
            }
            if (overhear_waiting()) {  // in its turn
                overhear_put(sound, played, false);
                if (!turn.listening && button_pressed() && !atomic_load(&testing)) {
                    press = true;
                    overhear_forget();
                }
                continue;
            }
        } else {
            --may_take;
        }
        const int64_t began = t0 ? t0 : esp_timer_get_time();
        if (hers) over.clean_us += esp_timer_get_time() - began;
        Heard heard = {0};
        if (hers && !was_hers) near_before = near;
        if (!hers && was_hers) {
            if (!turn.listening) {  // nobody interrupted her: no trace of her voice is to be left
                near = near_before;
                forget_before();
            }
            show_over_her(&over);
        }
        was_hers = hers;
        keep(sound, turn.listening);
        near_feed(&near, level_of(sound), turn.listening || hers);
        if (hers && !turn.listening) {  // only the wake word counts now
            const int waiting = overhear_waiting();
            wake_over_her(sound, &heard, &over);
            const int took = (int)(esp_timer_get_time() - began);
            voice_disturbed(took);
            block_us += (took - block_us) / 8;
            ++over.blocks;
            over.busy_us += took;
            if (waiting > over.most_waiting) over.most_waiting = waiting;
            if (heard.wake_percent > over.surest) over.surest = heard.wake_percent;
            over.wakes += heard.wake;
            if (!heard.wake || (atomic_load(&testing) && atomic_load(&talk_over_ms) != TALKING)) continue;
            atomic_store(&talk_over_ms, 0);
            interrupt_her();
            hers_ms = 0;  // the speaker is off at once
        }
        const int window = hers ? 0 : atomic_exchange(&open_ms, 0);
        if (window) turn_open(&turn, window);
        const bool answered = heard.wake || hearing_feed(sound, block, HEAR_SPEECH | ((!turn.listening || turn.answer) && !atomic_load(&answering) ? HEAR_WAKE : 0), &heard);
        if (!turn.listening && !atomic_load(&testing)) show_level(sound, (int)(esp_timer_get_time() - began), heard.wake_percent);
        if (button_pressed() && !atomic_load(&testing)) press = true;
        if (!answered) continue;

        // Speech counts only from close by: the TV neither keeps a sentence open nor starts an answer.
        const bool speech = turn.listening ? near_speech(&near, heard.speech)
                            : heard.speech && (atomic_load(&open_to_all)
                                               || near_loudest(&near, NEAR_HOLD_MS) * 100LL >= (int64_t)wake_voice * TOO_QUIET);
        if (speech) last_speech = began;
        const bool answer = turn.answer;
        const bool idle = !atomic_load(&answering) || (hers && heard.wake);  // else a press waits until the last answer is worked out
        if (turn.listening && !turn.answer) press = false;  // already listening: a second squeeze must not lose words
        const TurnEvent event = press && idle ? turn_press(&turn) : turn_step(&turn, heard.wake, speech, idle, hearing_step_ms());
        if (turn.listening && event != TURN_WOKEN && event != TURN_PRESSED && event != TURN_ANSWER && atomic_load(&kept_from) == NOT_YET) {
            if (turn.speech_ms >= TURN_SPEECH_MS) sentence_begins(before_turn + turn.began_ms * PER_MS, wake_end, wake_end && (!turn.broken || turn.began_ms < TURN_WAKE_TAIL_MS), near.room);
        }
        if (event == TURN_NONE) continue;
        if (event == TURN_WOKEN) {
            start_keeping(hearing_wake_ms());
            before_turn = wake_end = atomic_load(&kept_count);
            near_begin(&near, NEAR_WAKE_MS);
            wake_voice = near.voice > 0 ? near.voice : 1;
        }
        if (event == TURN_PRESSED) {
            start_keeping(BEFORE_PRESS_MS);
            before_turn = atomic_load(&kept_count);
            wake_end = 0;
            near_wait(&near);
            press = false;
        }
        if (event == TURN_ANSWER) {
            start_keeping(BEFORE_ANSWER_MS);
            atomic_store(&kept_from, 0);
            near_begin(&near, BEFORE_ANSWER_MS);
        }
        if (event == TURN_PRESSED || event == TURN_WOKEN || event == TURN_ANSWER) pressed = event == TURN_PRESSED;
        if (event == TURN_ENDED && pressed && near.voice > 0) wake_voice = near.voice;  // no wake word to measure by
        if (event == TURN_TRY || event == TURN_RESUMED || event == TURN_WOKEN || event == TURN_PRESSED) atomic_fetch_add(&current_try, 1);
        if (event == TURN_ENDED) {
            atomic_store(&answering, true);
            if (!answer) voice_wake_speaker(true);  // she will say something to this; to what came without the wake word perhaps not
        }
        const Message m = {event, atomic_load(&current_try), atomic_load(&kept_from), atomic_load(&kept_count), last_speech, answer, (int)(100LL * near.voice / wake_voice)};
        xQueueSend(messages, &m, portMAX_DELAY);
    }
}

static void nothing(void *arg, int part) { (void)arg, (void)part; }

// How much of one core the listening takes: a second of silence, as fast as it goes.
static double listening_cost(void)
{
    static const int16_t quiet[MAX_BLOCK];
    Heard heard;
    const int64_t t0 = esp_timer_get_time();
    for (int at = 0; at < HEARING_RATE; at += block) hearing_feed(quiet, block, HEAR_WAKE | HEAR_SPEECH, &heard);
    return (esp_timer_get_time() - t0) / 1e4;
}

static void go_to_update_mode(void);

static int not_wanted(void) { return atomic_load(&current_try) != trying; }

// Follows one conversation turn, from the wake word to the words. Returns how it ended, or TURN_NONE when nothing
// happened for wait ticks.
static TurnEvent take_turn(char *text, size_t size, TickType_t wait)
{
    int answered = -1, restarts = 0;
    bool listening = false;
    int from = NOT_YET;  // where the ear's work ahead started
    EarTimes times = {0};
    EarBodyTimes body = {0};
    int64_t ready = 0;
    Message m;
    text[0] = '\0';
    for (;;) {
        if (!xQueueReceive(messages, &m, listening ? pdMS_TO_TICKS(AHEAD_EVERY_MS) : wait)) {
            if (!listening) return TURN_NONE;
            if (update_mode_wanted()) go_to_update_mode();  // the same press made her listen: nobody is asking anything
            const int start = atomic_load(&kept_from);
            if (start != from) ear_listen_new();
            from = start;
            const int samples = atomic_load(&kept_count) - from;
            if (from != NOT_YET && samples > 0) ear_listen_ahead(kept + from, samples);
            continue;
        }
        while (overhear_waiting()) vTaskDelay(1);  // what was heard over her lies where the ear works (overhear.h)
        switch (m.what) {
        case TURN_WOKEN:
        case TURN_PRESSED:
        case TURN_ANSWER:
            if (m.what == TURN_PRESSED) printf("\n[button] I'm listening...\n");
            else if (m.what == TURN_WOKEN) printf("\n[%s] I'm listening...\n", hearing_wake_word());
            else printf("\n[an answer?] I'm listening...\n");
            ear_listen_new();
            from = NOT_YET;
            listening = true;
            break;
        case TURN_TRY:
            trying = m.number;
            if (not_wanted()) break;
            if (m.from == NOT_YET) m.from = 0;
            if (m.from != from) ear_listen_new();
            from = m.from;
            ear_body_times(1);
            if (ear_listen(kept + from, m.samples - from, text, size, 1, &times, not_wanted) == 0) {
                answered = m.number;
                ready = esp_timer_get_time();
                body = ear_body_times(0);
            }
            break;
        case TURN_RESUMED:
            ++restarts;
            break;
        case TURN_SHUT:
            printf("[no answer] back to waiting for \"%s\"\n", hearing_wake_word());
            return m.what;
        case TURN_NOTHING:
            printf("[nothing said] back to waiting\n");
            return m.what;
        case TURN_ENDED: {
            const int64_t now = esp_timer_get_time();
            if (answered != m.number) text[0] = '\0';
            if (!m.answer && m.from <= 0) wake_cut(text, hearing_wake_word());
            printf("  heard: %s\n", text[0] ? text : "(no words)");
            if (m.answer) printf("  loudness: %d%% of the wake word's\n", m.loudness);
            const int asked_ms = thinking_answer(text, m.answer, m.loudness < TOO_QUIET);
            Spoken spoken = {0};
            if (thinking_reply() && voice_ready()) {
                atomic_store(&speaking, true);
                voice_say(thinking_reply(), thinking_speed(), &spoken);
                atomic_store(&speaking, false);
                if (spoken.began_at)
                    printf("  she speaks: first sound %.2f s after the speech stopped, %.1f s of speech made in %.1f s, the speaker waited %d time%s%s\n",
                           (spoken.began_at - m.quiet_at) / 1e6, spoken.sound_ms / 1e3, (spoken.text_ms + spoken.voice_ms) / 1e3, spoken.waits,
                           spoken.waits == 1 ? "" : "s", spoken.stopped ? " (interrupted)" : "");
                else printf("  *** SHE COULD NOT SAY IT ***\n");
            }
            voice_wake_speaker(false);
            if (asked_ms > 0) printf("  (she asked something: %.0f s to answer without \"%s\")\n", ((spoken.began_at ? 0 : asked_ms) + TURN_ANSWER_MS) / 1000.0, hearing_wake_word());
            const double work = (times.features_us + times.front_us + times.body_us + times.words_us) / 1e6;
            printf("  %.1f s of sound (%.1f s of silence left out), %.2f s of thinking, started early and restarted %d time%s\n",
                   (double)(m.samples - (m.from > 0 ? m.from : 0)) / HEARING_RATE, (m.from > 0 ? m.from : 0) / (double)HEARING_RATE, work, restarts, restarts == 1 ? "" : "s");
            printf("  words ready %.2f s after the speech stopped (thinking alone: %.2f s)\n", (now - m.quiet_at) / 1e6,
                   (ready - m.quiet_at) / 1e6);
            printf("  ms: features %d, front %d, layers: int8 %d, attention %d, softmax %d, conv %d, rest %d\n",
                   (int)(times.features_us / 1000), (int)(times.front_us / 1000), (int)(body.dense_us / 1000),
                   (int)(body.attention_us / 1000), (int)(body.softmax_us / 1000), (int)(body.conv_us / 1000),
                   (int)(body.other_us / 1000));
            const int64_t t = esp_timer_get_time();
            if (asked_ms >= 0) until = asked_ms && !spoken.stopped ? t + ((spoken.began_at ? AFTER_SPEECH_MS : asked_ms) + TURN_ANSWER_MS) * 1000LL : 0;
            atomic_store(&open_to_all, thinking_worried());
            if (until > t) atomic_store(&open_ms, (int)((until - t) / 1000) + 1);
            atomic_store(&answering, false);
            return m.what;
        }
        default:
            break;
        }
    }
}

static bool somebody_speaks(void) { return uxQueueMessagesWaiting(messages) > 0; }

// While nobody speaks, the beginnings of what she will probably say next are made: a joke, a story, a fact. One at a time.
static void prepare(void)
{
    static char text[1024];
    static int places = VOICE_PLACES;  // fewer when this board has no memory for them all
    if (!voice_ready() || esp_timer_get_time() < until + PREPARE_AFTER_MS * 1000LL) return;
    for (int i = 0; i < places && !somebody_speaks() && thinking_next(i, text, sizeof text); ++i) {
        if (voice_prepare(i, text, thinking_speed(), somebody_speaks)) continue;
        if (!somebody_speaks()) places = i;
        return;
    }
}

static int typed(void)  // a letter from the PC, or 0
{
    char c;
    return read(STDIN_FILENO, &c, 1) == 1 ? c : 0;
}

// The long test (tools/toy_log.py --hours): the recording again and again, through the whole toy, with the speaker off.
// Every round must hear the same words, and the memory must not go down. In every second round the recording also talks
// over her answer, each time at another moment: she must stop, and answer that. The letter q or the button ends it.
static void long_test(char *text, size_t size)
{
    static char first[1024], answer[64];  // answer: how her first one begins
    int rounds = 0, wrong = 0, over = 0, stopped = 0;
    const int64_t began = esp_timer_get_time();
    printf("\n[long test] started: a recording says \"%s\"\n", SELFTEST_SAYS);
    voice_silent(true);
    atomic_store(&long_testing, true);
    for (first[0] = 0; typed() != 'q' && !button_pressed();) {
        vTaskDelay(pdMS_TO_TICKS(2 * AFTER_SPEECH_MS));  // she is still deaf from her own answer: the wake word would be lost
        atomic_store(&open_ms, 0);
        atomic_store(&test_at, 0);
        atomic_store(&testing, true);
        const bool talk_over = overhears && rounds % 2;
        if (talk_over) atomic_store(&talk_over_ms, TEST_OVER_FIRST_MS + over * TEST_OVER_STEP_MS % TEST_OVER_MOST_MS);
        const TurnEvent how = take_turn(text, size, pdMS_TO_TICKS(TEST_WAIT_MS));
        const bool heard = how == TURN_ENDED && text[0];
        if (heard && !first[0]) {  // what the first round heard, not an empty one
            strlcpy(first, text, sizeof first);
            strlcpy(answer, thinking_reply() ? thinking_reply() : "", sizeof answer);
        }
        bool same = heard && !strcmp(first, text);
        if (talk_over) {
            const bool heard_over_her = atomic_exchange(&talk_over_ms, 0) == 0;
            ++over;
            stopped += heard_over_her;
            // Her answer counts here, not each word: her voice was still in the beginning of the sound.
            const bool again = heard_over_her && take_turn(text, size, pdMS_TO_TICKS(TEST_WAIT_MS)) == TURN_ENDED && thinking_reply()
                               && !strncmp(answer, thinking_reply(), strlen(answer));
            same = same && again;
        }
        ++rounds;
        wrong += !same;
        printf("[long test] round %d after %.0f min: %s, %d wrong so far; free PSRAM %u KB (never under %u), fast memory %u KB (never under %u)\n",
               rounds, (esp_timer_get_time() - began) / 6e7, same ? "right" : "WRONG", wrong,
               (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024), (unsigned)(heap_caps_get_minimum_free_size(MALLOC_CAP_SPIRAM) / 1024),
               (unsigned)(heap_caps_get_free_size(EAR_FAST_MEMORY) / 1024), (unsigned)(heap_caps_get_minimum_free_size(EAR_FAST_MEMORY) / 1024));
    }
    voice_silent(false);
    atomic_store(&testing, false);
    atomic_store(&long_testing, false);
    printf("[long test] ended: %d rounds, %d wrong; talked over her %d times, she stopped %d times\n", rounds, wrong, over, stopped);
}

static bool same_print(const Fingerprint *a, const Fingerprint *b) { return a->crc == b->crc && a->samples == b->samples; }

// The voice test (tools/toy_log.py --voice): is her sound the same each time she says the same? What she would say next (jokes,
// stories, facts) again and again, with the speaker off. Before every second round the ear works through a recording, because
// it uses the same memory. Three places are looked at: what she makes, what is left of it in the memory when it has been played,
// and what reached the sound chip. The letter q or the button ends it.
static void voice_test(char *text, size_t size)
{
    static struct { char *text; Fingerprint made, played; } said[VOICE_PLACES];
    int texts = 0, times = 0, made = 0, kept = 0, played = 0, waits = 0, peak = 0;
    bool over = false;
    voice_silent(true);
    atomic_store(&long_testing, true);
    while (texts < VOICE_PLACES && thinking_next(texts, text, size) && (said[texts].text = strdup(text))) ++texts;
    printf("\n[voice test] started: %d texts, %d times each\n", texts, VOICE_ROUNDS);
    for (int round = 0; round < VOICE_ROUNDS && !over; ++round) {
        if (round % 2) {
            vTaskDelay(pdMS_TO_TICKS(2 * AFTER_SPEECH_MS));
            atomic_store(&open_ms, 0);
            atomic_store(&test_at, 0);
            atomic_store(&testing, true);
            take_turn(text, size, pdMS_TO_TICKS(TEST_WAIT_MS));
            atomic_store(&testing, false);
        }
        for (int i = 0; i < texts && !over; ++i) {
            Spoken spoken;
            vTaskDelay(pdMS_TO_TICKS(PLAYED_MS));
            played_print = (Fingerprint){0};
            atomic_store(&print_it, true);
            atomic_store(&speaking, true);
            voice_say(said[i].text, thinking_speed(), &spoken);
            vTaskDelay(pdMS_TO_TICKS(PLAYED_MS));
            atomic_store(&speaking, false);
            atomic_store(&print_it, false);
            over = spoken.stopped || typed() == 'q' || button_pressed();
            if (over) break;
            vTaskDelay(pdMS_TO_TICKS(PLAYED_MS));
            if (!round) said[i].made = spoken.made, said[i].played = played_print;
            const bool m = same_print(&spoken.made, &said[i].made), k = same_print(&spoken.made, &spoken.kept), p = same_print(&played_print, &said[i].played);
            ++times, made += !m, kept += !k, played += !p, waits += spoken.waits;
            if (spoken.made.peak > peak) peak = spoken.made.peak;
            printf("[voice test] round %d of %d, text %d: made %08" PRIx32 " %s, memory %s, played %08" PRIx32 " %d of %d %s\n", round + 1, VOICE_ROUNDS, i + 1,
                   spoken.made.crc, m ? "same" : "DIFFERENT", k ? "same" : "DIFFERENT", played_print.crc, played_print.samples, spoken.made.samples, p ? "same" : "DIFFERENT");
        }
    }
    for (int i = 0; i < texts; ++i) printf("[voice test] text %d is: %s\n", i + 1, said[i].text), free(said[i].text);
    voice_silent(false);
    atomic_store(&long_testing, false);
    printf("[voice test] ended: said %d times; different when made %d, spoiled in the memory %d, different when played %d; the speaker waited %d times; loudest %d of 32767%s\n",
           times, made, kept, played, waits, peak, over ? " (stopped early)" : "");
}

// Something she says by herself, and not as an answer.
static void say(const char *words)
{
    Spoken spoken;
    printf("\n%s: %s\n", thinking_name(), words);
    if (!voice_ready()) return;
    atomic_store(&speaking, true);
    voice_say(words, thinking_speed(), &spoken);
    atomic_store(&speaking, false);
}

static void go_to_update_mode(void)
{
    say(UPDATE_SAYS);
    update_mode_start();
}

// The first thing she says. After a fault she starts again without a word: it can be the middle of the night.
static void greet(void)
{
    char words[160], what[80];
    const News news = news_take();
    const esp_reset_reason_t why = esp_reset_reason();
    if (news == NEWS_LEARNED) {
        thinking_learned(what, sizeof what);
        snprintf(words, sizeof words, LEARNED_SAYS, what[0] ? what : LEARNED_ANYTHING);
        say(words);
    } else if (news == NEWS_NOTHING_NEW) {
        say(NOTHING_NEW_SAYS);
    } else if (why == ESP_RST_POWERON || why == ESP_RST_EXT || why == ESP_RST_USB) {
        snprintf(words, sizeof words, HELLO_SAYS, thinking_name());
        say(words);
    }
}

void app_main(void)
{
    static char text[1024];
    printf("\nTHE TOY on the ESP32-P4: ear version 12, brain and Jenny's voice, live\n");
    const int64_t t0 = esp_timer_get_time();
    const char *wrong = ear_tables_load();
    if (!wrong) wrong = thinking_init();
    if (wrong) {
        printf("could not start: %s\nDONE\n", wrong);
        return;
    }
    printf("the ear's tables and the brain unpacked and checked in %.1f s\n", (esp_timer_get_time() - t0) / 1e6);
    thinking_check();
    if (room_init()) {
        printf("could not start: no memory for the work room\nDONE\n");
        return;
    }
    const char *silent = voice_init();
    if (silent) printf("[voice] she cannot speak: %s. Her answers are shown.\n", silent);
    const int ear = ear_listen_init();
    const int hearing = ear ? 0 : hearing_init();
    messages = xQueueCreate(16, sizeof(Message));
    before_size = (hearing_wake_ms() > BEFORE_ANSWER_MS ? hearing_wake_ms() : BEFORE_ANSWER_MS) * PER_MS;
    longest = before_size + (TURN_LONGEST_MS + 1000) * PER_MS;
    before = heap_caps_calloc(before_size, sizeof *before, MALLOC_CAP_SPIRAM);
    kept = heap_caps_malloc(longest * sizeof *kept, MALLOC_CAP_SPIRAM);
    if (ear || hearing || !messages || !before || !kept) {
        printf("could not start: ear %d, hearing %d, free PSRAM %u KB\nDONE\n", ear, hearing,
               (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024));
        return;
    }
    room_print();
    block = hearing_step_ms() * PER_MS;
    if (block > MAX_BLOCK) {
        printf("could not start: the wake word model reads %d samples at a time, over %d\nDONE\n", block, MAX_BLOCK);
        return;
    }
    const esp_err_t microphone = sound_init(), button = button_init();
    printf("free PSRAM %u KB, free fast memory %u KB, microphone %s, button %s\n", (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024),
           (unsigned)(heap_caps_get_free_size(EAR_FAST_MEMORY) / 1024), esp_err_to_name(microphone), esp_err_to_name(button));

    const char *deaf = microphone == ESP_OK ? overhear_init(block, HEARING_RATE) : "no microphone";
    overhears = !deaf;
    if (deaf) printf("[over her] only the button can interrupt her: %s\n", deaf);
    else printf("[over her] saying \"%s\" interrupts her\n", hearing_wake_word());

    if (xTaskCreatePinnedToCore(hearing_task, "hearing", HEARING_STACK, NULL, HEARING_PRIORITY, &hearer, 1) != pdPASS) {
        printf("could not start the hearing task\nDONE\n");
        return;
    }
    two_cores_run(nothing, NULL);  // starts the second core's helper, which needs fast memory of its own
    const size_t fast = ear_body_use_fast_memory(LEAVE_FAST);
    // Fetching ahead is for the ear's tables: kept only if it does not hold up the listening.
    const double without = listening_cost();
    ear_memory_fetch_ahead(true);
    const double with = listening_cost();
    const bool ahead = with < without * 1.1;
    ear_memory_fetch_ahead(ahead);
    printf("listening takes %.1f%% of one core, %.1f%% with fetch ahead (%s); the ear got %u KB of fast memory\n", without, with,
           ahead ? "on" : "off", (unsigned)(fast / 1024));
    if ((ahead ? with : without) > LISTENING_MOST) printf("*** TOO SLOW: it will miss words. Please tell Claude. ***\n");

    if (microphone != ESP_OK) {
        printf("The microphone did not start (%s), so I can't listen live.\nDONE\n", esp_err_to_name(microphone));
        return;
    }
    xTaskNotifyGive(hearer);
    greet();
    update_mode_watch();
    printf("\nREADY. Press BOOT once or say \"%s\", then ask something. (Ctrl+] to leave.)\n", hearing_wake_word());
    for (;;) {
        if (take_turn(text, sizeof text, pdMS_TO_TICKS(LOOK_FOR_PC_MS)) != TURN_NONE) continue;
        const int letter = typed();
        if (letter == 'l') long_test(text, sizeof text);
        else if (letter == 'v') voice_test(text, sizeof text);
        else if (update_mode_wanted()) go_to_update_mode();
        else prepare();
    }
}
