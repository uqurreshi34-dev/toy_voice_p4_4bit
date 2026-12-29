// Hearing a child while she speaks. What the microphone heard and what the speaker played wait here in a row, until there is
// time to take her voice out of it (echo.h): her speech comes first, so that listening never makes her pause. The row lies in the
// shared room (room.h): the ear may only begin when nothing waits any more.
#pragma once
#include <stdbool.h>
#include <stdint.h>

// Once, after sound_init and when everybody has their part of the room. NULL, or why it cannot be done here: then the toy
// is deaf while she speaks. block: samples in each piece of sound.
const char *overhear_init(int block, int rate);

// hers: she could be heard in it, so it needs cleaning. When there is no room left the oldest is lost.
void overhear_put(const int16_t *microphone, const int16_t *played, bool hers);
bool overhear_take(int16_t *sound, bool *hers);  // the oldest, cleaned; false: nothing is waiting
// Could somebody else be speaking in what was taken last? When in doubt, yes: only then the wake word model has to work.
bool overhear_somebody(void);
int overhear_waiting(void);                      // blocks; may be asked by any task
void overhear_forget(void);                      // what is waiting is not wanted any more
int overhear_lost(void);                         // blocks lost since the last time it was asked
