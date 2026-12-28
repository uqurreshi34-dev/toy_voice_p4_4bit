// Jenny's text front end on the chip: JARVIS's jenny_text, in C.
//   jenny_to_ascii      jenny_text.to_ascii (quotes, dashes, accents; everything else left out)
//   jenny_heteronyms    jenny_text.heteronyms, with a small trained judge in place of spaCy:
//                       "she saves lives" / "Umer lives here", "I have read" / "I will read"
//   jenny_respell       jenny_text.respell: her blind-spot words in spellings she says clearly
#pragma once

#include <stddef.h>

// text (UTF-8) -> plain ASCII in out (always 0-terminated). Returns the length written.
size_t jenny_to_ascii(const char *text, char *out, size_t out_size);

// phonemes: espeak's reading of the text. Writes the phonemes with each heteronym read by its part
// of speech to out (0-terminated). punctuation: Jenny's punctuation (jenny.json), stripped from a
// phoneme word's end when matching. Returns the number of words changed, or -1 if out is too small.
int jenny_heteronyms(const char *text, const char *phonemes, const char *punctuation, char *out,
                     size_t out_size);

// jenny_text.respell: each phoneme word Jenny says too quietly (jenny_respell.h, measured by
// tools/find_blind_spots.py) swapped for the spelling she says clearly, its punctuation kept. Returns
// the number of words changed, or -1 if out is too small.
int jenny_respell(const char *phonemes, const char *punctuation, char *out, size_t out_size);
