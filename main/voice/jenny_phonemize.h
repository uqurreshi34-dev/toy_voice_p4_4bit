// Text to Jenny's phonemes on the chip: JARVIS's jenny_text.pre_phonemize + espeak(), i.e. espeak-ng
// 1.52.0 driven exactly as phonemizer 3.4.0 drives it (en-us, punctuation kept, stress marks kept).
#pragma once

#include <stddef.h>

// Starts espeak-ng with its data at data_path (the folder holding phontab, en_dict ...). 0 = ready.
int jenny_espeak_init(const char *data_path);

// jenny_text.spell_money: each amount after a currency sign said in words ("$2.50" -> "2 dollars and
// 50 cents", "\u00a33" -> "3 pounds"). A new string (free it), or NULL if out of memory.
char *jenny_spell_money(const char *text);

// jenny_text.spell_web: each web or email address said in words ("bbc.co.uk." -> "bbc dot co dot uk.",
// "a@b.com" -> "a at b dot com"). A new string (free it), or NULL if out of memory.
char *jenny_spell_web(const char *text);

// jenny_text.pre_phonemize: money and web addresses spelled out (jenny_spell_money, jenny_spell_web),
// then ASCII, lower case, abbreviations spelled out, brackets dropped, no space before ;:,.!? and
// single spaces. Returns the length, or -1 if out is too small.
int jenny_pre_phonemize(const char *text, char *out, size_t out_size);

// jenny_text.espeak()(clean): espeak's phonemes for text already through jenny_pre_phonemize.
// Returns the length, or -1 on error or if out is too small.
int jenny_espeak(const char *clean, char *out, size_t out_size);
