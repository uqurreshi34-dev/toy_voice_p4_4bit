#pragma once
#include <stddef.h>
extern unsigned char ear_tables[EAR_TABLES_SIZE] asm("ear_weights_bin");   // the size comes from CMakeLists.txt
const char *ear_tables_load(void);   // NULL when they are there, otherwise what is wrong
