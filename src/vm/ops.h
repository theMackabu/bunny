#ifndef VM_OPS_H
#define VM_OPS_H

#include <stdlib.h>
#include <string.h>

#include "types.h"
#include "utils.h"

VM* vm_create(int code_cap, int stack_cap) {
  VM* vm = malloc(sizeof(VM));
  vm->code = malloc(sizeof(Instruction) * code_cap);
  
  vm->code_size = 0;
  vm->entry_point = 0;
  
  vm->stack = malloc(sizeof(Value) * stack_cap);
  vm->sp = 0;
  
  vm->call_stack = malloc(sizeof(int) * 64);
  vm->csp = 0;
  
  vm->functions = malloc(sizeof(Function) * 16);
  vm->func_count = 0;
  
  vm->externs = malloc(sizeof(ExternFunc) * 16);
  vm->extern_count = 0;
  
  return vm;
}

static inline void vm_register(VM* vm, const char* name, ExternFn fn) {
  vm->externs[vm->extern_count++] = (ExternFunc){(char*)name, fn};
}

static inline void emit(VM* vm, Opcode op, int operand) {
  vm->code[vm->code_size].op = op;
  vm->code[vm->code_size].operand = operand;
  vm->code_size++;
}

int find_param(Function* func, const char* name) {
  range(i, func->params) if (strcmp(func->param_names[i], name) == 0) return func->params - 1 - i;
  return -1;
}

int find_function(VM* vm, const char* name) {
  range(i, vm->func_count) if (strcmp(vm->functions[i].name, name) == 0) return i;
  return -1;
}

int find_extern(VM* vm, const char* name) {
  range(i, vm->extern_count) if (strcmp(vm->externs[i].name, name) == 0) return i;
  return -1;
}

void vm_free(VM* vm) {
  range(i, vm->func_count) {
    free(vm->functions[i].name);
    free_strings(vm->functions[i].param_names, vm->functions[i].params);
  }
  
  free(vm->functions);
  free(vm->externs);
  free(vm->code);
  free(vm->stack);
  free(vm->call_stack);
  free(vm);
}

#endif
