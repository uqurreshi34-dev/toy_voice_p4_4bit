// Takes the wake word off the start of what was heard: "hey jarvis tell me a riddle" -> "tell me a riddle".
//
// The ear is given the wake word too, because children say it and their question in one breath: sound that starts in
// the middle of a word makes a mess of the next one. The ear may spell the name its own way ("he drvis"), and may
// run it into the next word, so the start that is most like the wake word goes. Works for any wake word.
#pragma once
void wake_cut(char *text, const char *wake_word);
