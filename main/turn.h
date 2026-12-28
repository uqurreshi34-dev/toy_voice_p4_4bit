// Whose turn is it? From two yes/no answers every few ms (was the wake word heard, is anyone speaking), decides
// when a child's sentence begins, when to start working it out, and when it is over. No hardware in here.
#pragma once
#include <stdbool.h>

// The ear starts at the first pause, not at the end: if the child carries on, that work is thrown away.
#define TURN_PAUSE_MS 90       // this much quiet: start working the words out
#define TURN_END_MS 800        // this much quiet: the child has finished (1.6% of 250 children's sentences cut short)
// The speech model takes about half a second to say that speech has ended, so the end of the wake word itself still
// counts as speech for up to 0.75 s (221 voices). Speech without a break after the wake word counts only from there.
#define TURN_WAKE_TAIL_MS 750
#define TURN_SPEECH_MS 180     // less speech than this is a cough or a bump, not a sentence
#define TURN_NOTHING_MS 6000   // nobody says anything after the wake word: go back to waiting for it
#define TURN_ANSWER_MS 5000    // after the toy has asked something: this long for an answer to begin, without the wake word
#define TURN_LONGEST_MS 20000  // a sentence longer than this is taken as it is

typedef enum {
    TURN_NONE,
    TURN_WOKEN,    // the wake word: keep the sound from here on
    TURN_TRY,      // a pause: work out what was said so far
    TURN_RESUMED,  // not finished after all: throw that away
    TURN_ENDED,    // finished: the last try is the answer
    TURN_NOTHING,  // nothing was said
    TURN_ANSWER,   // someone speaks after a question, without the wake word: keep the sound from a little before
    TURN_SHUT,     // nobody answered the question
    TURN_PRESSED,  // the button: keep the sound from here on
} TurnEvent;

typedef struct {
    bool listening, trying, broken;  // broken: it has been quiet since the wake word
    bool answer;                     // listening without the wake word; saying it still works, and starts anew
    int since_wake_ms, speech_ms, quiet_ms, open_ms;  // open_ms: what is left of the time for an answer
    int began_ms;                    // the sentence began this long after the wake word or the button
} Turn;

// The toy has asked something: an answer may begin within ms.
void turn_open(Turn *turn, int ms);

// The button was pressed: listen, whatever was going on. Not while the last answer is still being worked out.
TurnEvent turn_press(Turn *turn);

// One step of step_ms. can_wake: false while the last answer is still being worked out.
TurnEvent turn_step(Turn *turn, bool wake, bool speech, bool can_wake, int step_ms);
