// A grown-up holds the talk button for UPDATE_HOLD_MS: the toy starts again as its update mode (update/), which makes
// its own Wi-Fi and takes new words from a phone. When that is done, or nobody comes, the toy is itself again.
#pragma once
#include <stdbool.h>

#define UPDATE_HOLD_MS 3000   // a press to talk is over long before; the toy itself gets a button of its own for this
#define UPDATE_SAYS "Okay! I am ready to learn something new. A grown-up can send it to me now."

void update_mode_watch(void);   // from now on it watches the button. After button_init
bool update_mode_wanted(void);  // the button was held for long enough
void update_mode_start(void);   // once the button is let go. Returns only if this toy cannot do it
