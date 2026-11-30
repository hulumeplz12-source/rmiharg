#pragma once
#include <stddef.h>
#define NULL ((void*)0)
#define EXIT_SUCCESS 0
#define EXIT_FAILURE 1
void *malloc(size_t n);
void *calloc(size_t n, size_t sz);
void *realloc(void *p, size_t n);
void free(void *p);
int atoi(const char *s);
long atol(const char *s);
double atof(const char *s);
long strtol(const char *s, char **end, int base);
unsigned long strtoul(const char *s, char **end, int base);
long long strtoll(const char *s, char **end, int base);
double strtod(const char *s, char **end);
void exit(int status) __attribute__((noreturn));
void abort(void) __attribute__((noreturn));
int abs(int n);
long labs(long n);
int system(const char *cmd);
char *getenv(const char *name);
void qsort(void *base, size_t n, size_t sz, int (*cmp)(const void*, const void*));
int rand(void);
void srand(unsigned int seed);
