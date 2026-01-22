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
  
  vm->stack = malloc(sizeof(bunny_t) * stack_cap);
  vm->sp = 0;
  
  vm->call_stack = malloc(sizeof(int) * 64);
  vm->csp = 0;
  
  vm->functions = malloc(sizeof(Function) * 16);
  vm->func_count = 0;
  
  vm->root = (Module){ strdup(""), NULL, 0, 0, NULL, 0, 0 };
  vm->cfuncs = NULL;
  vm->cfunc_count = 0;
  vm->cfunc_cap = 0;
  vm->error = NULL;
  
  return vm;
}

Module* vm_module(Module* parent, const char* name) {
  char path[256];
  if (parent->name[0]) snprintf(path, sizeof(path), "%s.%s", parent->name, name);
  else snprintf(path, sizeof(path), "%s", name);
  
  range(i, parent->child_count) {
    if (strcmp(parent->children[i].name, path) == 0) return &parent->children[i];
  }
  
  if (parent->child_count >= parent->child_cap) {
    parent->child_cap = parent->child_cap ? parent->child_cap * 2 : 4;
    parent->children = realloc(parent->children, sizeof(Module) * parent->child_cap);
  }
  
  Module* child = &parent->children[parent->child_count++];
  *child = (Module){ strdup(path), NULL, 0, 0, NULL, 0, 0 };
  return child;
}

void vm_fn(VM* vm, Module* m, const char* name, cfunc_fn fn) {
  char path[256];
  if (m->name[0]) snprintf(path, sizeof(path), "%s.%s", m->name, name);
  else snprintf(path, sizeof(path), "%s", name);
  
  cfunc* f = malloc(sizeof(cfunc));
  f->name = name;
  f->path = strdup(path);
  f->call = fn;
  
  if (m->func_count >= m->func_cap) {
    m->func_cap = m->func_cap ? m->func_cap * 2 : 4;
    m->funcs = realloc(m->funcs, sizeof(cfunc*) * m->func_cap);
  }
  m->funcs[m->func_count++] = f;
  
  if (vm->cfunc_count >= vm->cfunc_cap) {
    vm->cfunc_cap = vm->cfunc_cap ? vm->cfunc_cap * 2 : 8;
    vm->cfuncs = realloc(vm->cfuncs, sizeof(cfunc*) * vm->cfunc_cap);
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

static void module_free(Module* m) {
  range(i, m->child_count) module_free(&m->children[i]);
  range(i, m->func_count) {
    free((void*)m->funcs[i]->path);
    free(m->funcs[i]);
  }
  free(m->children);
  free(m->funcs);
  free(m->name);
}

static void strings_free(VM* vm) {
  range(i, vm->func_count) {
    free(vm->functions[i].name);
    free_strings(vm->functions[i].param_names, vm->functions[i].params);
  }
}

void vm_free(VM* vm) {
  strings_free(vm);
  module_free(&vm->root);
  
  free(vm->cfuncs);
  free(vm->functions);
  free(vm->code);
  free(vm->stack);
  free(vm->call_stack);
  free(vm);
}

#endif
