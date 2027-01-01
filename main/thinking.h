// The brain: what the child said in, what the toy says out.
#pragma once
#include <stdbool.h>
#include <stddef.h>
const char *thinking_init(void);          // NULL when it is ready, otherwise what is wrong
void thinking_check(void);                // the sentences in check.txt: the same answers as on the PC?
// Prints the answer. answer: said without the wake word, after a question; far: from further away than the wake word
// was. When the toy asks something, returns how long saying it takes, in ms: the time for an answer begins after that.
// THINKING_IGNORED: it was no answer, and her question still stands.
#define THINKING_IGNORED (-1)
int thinking_answer(const char *said, bool answer, bool far);
bool thinking_next(int which, char *to, size_t size);  // what she will say when next asked for a joke, a story ...: 0, 1, 2; false: no more
const char *thinking_name(void);   // the toy's own name
void thinking_learned(char *to, size_t size);  // how to ask for something from the pack that came last: a joke about dinosaurs
const char *thinking_reply(void);  // what she says to that, NULL: nothing
double thinking_speed(void);       // how fast she speaks: the brain pack's voice_speed, 1 is her own pace
bool thinking_worried(void);  // she has just asked whether the child is okay: even a very quiet answer counts
