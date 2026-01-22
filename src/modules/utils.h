#ifndef UTILS_H
#define UTILS_H

#include <stdio.h>
#include <stdlib.h>

#define range(i, n) for (int i = 0; i < (n); i++)
#define each(i, list) range(i, (list)->count)

#define free_strings(arr, n) { range(_i, n) free((arr)[_i]); free(arr); }
#define die(fmt, ...) (fprintf(stderr, fmt "\n", ##__VA_ARGS__), EXIT_FAILURE)

#define each_arg(i, args, argc) for (int i = 0; i < argc; i++)
#define arg(i) args[i].value

#endif
