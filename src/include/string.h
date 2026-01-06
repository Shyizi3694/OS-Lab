#ifndef __STRING_H__
#define __STRING_H__

#include "stdint.h"

void *memset(void *, int, uint64_t);
void *memcpy(void *dest, const void *src, uint64_t n);

// [Lab6 新增]
uint64_t strlen(const char *s);
int memcmp(const void *s1, const void *s2, uint64_t n);

// [可选，建议预留]
char *strcpy(char *dest, const char *src);
int strcmp(const char *s1, const char *s2);

#endif