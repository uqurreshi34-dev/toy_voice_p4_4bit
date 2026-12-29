// A pronunciation list: words she says differently from how they are written (knowledge/say_as.txt).
#pragma once
#include <stddef.h>

// text with each listed word as it is said, in out (always 0-terminated when size > 0). Returns the length it has or would
// need, like snprintf. list: lines of "written = said", # begins a remark.
size_t say_as(const char *list, const char *text, char *out, size_t size);
