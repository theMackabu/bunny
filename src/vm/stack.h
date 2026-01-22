#ifndef VM_STACK_H
#define VM_STACK_H

#include "types.h"

static inline void vm_push(VM* vm, Value v) { vm->stack[vm->sp++] = v; }
static inline Value vm_pop(VM* vm) { return vm->stack[--vm->sp]; }

#endif
