#ifndef BUILTIN_H
#define BUILTIN_H

#include <stdio.h>
#include "vm/types.h"

bunny_t console_log(VM* vm, bunny_t* args, int argc);
bunny_t fn_gc_info(VM* vm, bunny_t* args, int argc);
bunny_t fn_gc_collect(VM* vm, bunny_t* args, int argc);

#endif