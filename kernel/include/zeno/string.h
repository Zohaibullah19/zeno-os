#ifndef ZENO_STRING_H
#define ZENO_STRING_H

#include <stddef.h>

/* Minimal freestanding memory/string helpers (no hosted libc). */
void  *kmemset(void *dst, int value, size_t n);
void  *kmemcpy(void *dst, const void *src, size_t n);
size_t kstrlen(const char *s);
int    kstrcmp(const char *a, const char *b);

#endif
