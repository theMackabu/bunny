#ifndef UTILS_H
#define UTILS_H

#include <stdio.h>
#include <stdlib.h>

#define range(i, n) for (int i = 0; i < (n); i++)
#define each(i, list) range(i, (list)->count)

#define die(fmt, ...) (fprintf(stderr, fmt "\n", ##__VA_ARGS__), EXIT_FAILURE)

#define each_arg(i, args, argc) for (int i = 0; i < argc; i++)
#define arg(i) bunny_as_int(args[i])

#endif
