#ifndef VM_OPS_H
#define VM_OPS_H

#include <stdlib.h>
#include <string.h>

#include "types.h"
#include "utils.h"

VM* vm_create(int code_cap, int stack_cap, Arena* parse_arena) {
  VM* vm = malloc(sizeof(VM));
  
  arena_init(&vm->arena, 4096);
  gc_init(&vm->gc);
  
  vm->code = ARENA_NEW_N(&vm->arena, Instruction, code_cap);
  vm->code_size = 0;
  vm->entry_point = 0;
  
  vm->stack = malloc(sizeof(bunny_t) * stack_cap);
  vm->sp = 0;
  
  vm->call_stack = malloc(sizeof(int) * 64);
  vm->csp = 0;
  
  vm->functions = ARENA_NEW_N(&vm->arena, Function, 16);
  vm->func_count = 0;
  vm->func_cap = 16;
  
  vm->root = (Module){arena_strdup(&vm->arena, ""), NULL, 0, 0, NULL, 0, 0};
  vm->cfuncs = NULL;
  vm->cfunc_count = 0;
  vm->cfunc_cap = 0;
  vm->strings = NULL;
  vm->string_count = 0;
  vm->string_cap = 0;
  vm->error = NULL;
  
  return vm;
}

int vm_add_string(VM* vm, const char* str) {
  if (vm->string_count >= vm->string_cap) {
    int new_cap = vm->string_cap ? vm->string_cap * 2 : 8;
    vm->strings = ARENA_GROW(&vm->arena, vm->strings, vm->string_count, new_cap, char*);
    vm->string_cap = new_cap;
  }
  vm->strings[vm->string_count] = arena_strdup(&vm->arena, str);
  return vm->string_count++;
}

Module* vm_module(VM* vm, Module* parent, const char* name) {
  char path[256];
  if (parent->name[0]) snprintf(path, sizeof(path), "%s.%s", parent->name, name);
  else snprintf(path, sizeof(path), "%s", name);
  
  range(i, parent->child_count) {
    if (strcmp(parent->children[i].name, path) == 0) return &parent->children[i];
  }
  
  if (parent->child_count >= parent->child_cap) {
    int new_cap = parent->child_cap ? parent->child_cap * 2 : 4;
    parent->children = ARENA_GROW(&vm->arena, parent->children, parent->child_count, new_cap, Module);
    parent->child_cap = new_cap;
  }
  
  Module* child = &parent->children[parent->child_count++];
  *child = (Module){arena_strdup(&vm->arena, path), NULL, 0, 0, NULL, 0, 0};
  return child;
}

void vm_fn(VM* vm, Module* m, const char* name, cfunc_fn fn) {
  char path[256];
  if (m->name[0]) snprintf(path, sizeof(path), "%s.%s", m->name, name);
  else snprintf(path, sizeof(path), "%s", name);
  
  cfunc* f = ARENA_NEW(&vm->arena, cfunc);
  f->name = name;
  f->path = arena_strdup(&vm->arena, path);
  f->call = fn;
  
  if (m->func_count >= m->func_cap) {
    int new_cap = m->func_cap ? m->func_cap * 2 : 4;
    m->funcs = ARENA_GROW(&vm->arena, m->funcs, m->func_count, new_cap, cfunc*);
    m->func_cap = new_cap;
  }
  m->funcs[m->func_count++] = f;
  
  if (vm->cfunc_count >= vm->cfunc_cap) {
    int new_cap = vm->cfunc_cap ? vm->cfunc_cap * 2 : 8;
    vm->cfuncs = ARENA_GROW(&vm->arena, vm->cfuncs, vm->cfunc_count, new_cap, cfunc*);
    vm->cfunc_cap = new_cap;
  }
  vm->cfuncs[vm->cfunc_count++] = f;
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

int find_cfunc(VM* vm, const char* path) {
  range(i, vm->cfunc_count) {
    if (strcmp(vm->cfuncs[i]->path, path) == 0) return i;
  }
  return -1;
}

bunny_t bunny_call(VM* vm, const char* path, bunny_t* args, int argc) {
  int idx = find_cfunc(vm, path);
  if (idx == -1) return bunny_error(vm, "function not found");
  return vm->cfuncs[idx]->call(vm, args, argc);
}

void vm_free(VM* vm) {
  gc_free_all(&vm->gc);
  arena_free(&vm->arena);
  
  free(vm->stack);
  free(vm->call_stack);
  free(vm);
}

#endif
