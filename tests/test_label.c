// What the toy's own code (update/main/label.c) makes of the label in this file. Built and run by tests/test_label.py.
#include <stdio.h>
#include <string.h>
#include "esp_partition.h"
#include "label.h"

static uint8_t flash[4096];
static const esp_partition_t place = {"label", 0, sizeof flash};

const esp_partition_t *esp_partition_find_first(int type, int subtype, const char *name)
{
    (void)type, (void)subtype;
    return strcmp(name, place.label) ? NULL : &place;
}
esp_err_t esp_partition_read(const esp_partition_t *p, size_t at, void *to, size_t size)
{
    if (at > p->size || size > p->size - at) return ESP_ERR_INVALID_SIZE;
    memcpy(to, flash + at, size);
    return ESP_OK;
}

int main(int count, char **names)
{
    memset(flash, 0xff, sizeof flash);
    FILE *file = count == 2 ? fopen(names[1], "rb") : NULL;
    if (!file) return 2;
    const size_t got = fread(flash, 1, sizeof flash, file);
    fclose(file);
    Label me;
    if (label_read(&me)) {
        printf("%s ", me.name);
        for (size_t i = 0; i < sizeof me.salt; ++i) printf("%02x", me.salt[i]);
        printf(" ");
        for (size_t i = 0; i < sizeof me.verifier; ++i) printf("%02x", me.verifier[i]);
    }
    else printf("no label");
    return got > sizeof flash;
}
