#include "topic.h"
#include <string.h>

TopicPart topic_next(const char *pack, size_t size, size_t *at, const char **text)
{
    static const struct { const char *name; TopicPart part; } PARTS[] = {{"@says ", TOPIC_SAYS}, {"@about ", TOPIC_ABOUT}, {"@heard ", TOPIC_HEARD}, {"@list ", TOPIC_LIST}};
    if (*at >= size) return TOPIC_END;
    const char *piece = pack + *at;
    const size_t length = strnlen(piece, size - *at);
    if (!length || length == size - *at) return TOPIC_WRONG;  // nothing in it, or it does not end
    *at += length + 1;
    *text = piece;
    if (*piece != '@') return TOPIC_LINE;
    for (size_t i = 0; i < sizeof PARTS / sizeof *PARTS; ++i) {
        const size_t n = strlen(PARTS[i].name);
        if (strncmp(piece, PARTS[i].name, n) || !piece[n]) continue;
        *text = piece + n;
        return PARTS[i].part;
    }
    return TOPIC_WRONG;
}

bool topic_good(const char *pack, size_t size)
{
    size_t at = 0;
    const char *text;
    bool says = false, about = false, list = false, line = false;
    for (TopicPart part; (part = topic_next(pack, size, &at, &text)) != TOPIC_END;) {
        if (part == TOPIC_WRONG || (part == TOPIC_LINE && !list)) return false;
        says |= part == TOPIC_SAYS;
        about |= part == TOPIC_ABOUT;
        list |= part == TOPIC_LIST;
        line |= part == TOPIC_LINE;
    }
    return says && about && line;
}
