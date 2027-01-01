// What is written in a pack: jokes, stories and facts about one thing, such as dinosaurs. Plain text, made by
// tools/make_topic.py: pieces that each end with a 0. First how it is called, then its lists:
//   @says dinosaur   @about dinosaurs   @heard t rex, triceratops   @list joke   Why ...?   @list story   Once ...
#pragma once
#include <stdbool.h>
#include <stddef.h>

typedef enum { TOPIC_END, TOPIC_SAYS, TOPIC_ABOUT, TOPIC_HEARD, TOPIC_LIST, TOPIC_LINE, TOPIC_WRONG } TopicPart;

// The next piece of a pack from *at on, and what it is. *text: its words, without what it is.
TopicPart topic_next(const char *pack, size_t size, size_t *at, const char **text);

bool topic_good(const char *pack, size_t size);  // all of it can be read, it has its names and at least one line
