#ifndef VM_OPS_H
#define VM_OPS_H

#include <stdlib.h>
#include <string.h>

#include "vm/gc.h"
#include "vm/types.h"
#include "modules/utils.h"

VM* vm_create(int code_cap, int stack_cap, Arena* parse_arena) {
  VM* vm = (VM*)malloc(sizeof(VM));
  
  arena_init(&vm->arena, 4096);
  gc_init(&vm->gc);
  
  vm->code = ARENA_NEW_N(&vm->arena, Instruction, code_cap);
  vm->code_size = 0;
  vm->code_cap = code_cap;
  vm->entry_point = 0;
  
  vm->stack = (bunny_t*)malloc(sizeof(bunny_t) * stack_cap);
  vm->sp = 0;
  
  vm->call_stack = (int*)malloc(sizeof(int) * 64);
  vm->csp = 0;
  
  vm->functions = ARENA_NEW_N(&vm->arena, Function, 16);
  vm->func_count = 0;
  vm->func_cap = 16;
  
  ObjObject* root_obj = gc_object(vm, 8);
  vm->root = (Module){arena_strdup(&vm->arena, ""), bunny_obj((Obj*)root_obj), NULL, 0, 0, NULL, 0, 0};
  vm->cfuncs = NULL;
  vm->cfunc_count = 0;
  vm->cfunc_cap = 0;
  vm->strings = (StringTable){NULL, 0, 0};
  vm->globals = (Globals){NULL, NULL, 0, 0};
  vm->error = NULL;
  
  return vm;
}

static inline void vm_global(VM* vm, const char* name, bunny_t val) {
  if (vm->globals.count >= vm->globals.cap) {
    int new_cap = vm->globals.cap ? vm->globals.cap * 2 : 8;
    vm->globals.names = ARENA_GROW(&vm->arena, vm->globals.names, vm->globals.count, new_cap, char*);
    vm->globals.values = ARENA_GROW(&vm->arena, vm->globals.values, vm->globals.count, new_cap, bunny_t);
    vm->globals.cap = new_cap;
  }
  vm->globals.names[vm->globals.count] = arena_strdup(&vm->arena, name);
  vm->globals.values[vm->globals.count] = val;
  vm->globals.count++;
}

static inline int find_global(VM* vm, const char* name) {
  range(i, vm->globals.count) {
    if (strcmp(vm->globals.names[i], name) == 0) return i;
  }
  return -1;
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
  
  ObjObject* mod_obj = gc_object(vm, 8);
  bunny_t mod_val = bunny_obj((Obj*)mod_obj);
  
  Module* child = &parent->children[parent->child_count++];
  *child = (Module){arena_strdup(&vm->arena, path), mod_val, NULL, 0, 0, NULL, 0, 0};
  
  if (!bunny_is_nil(parent->obj)) {
    ObjObject* parent_obj = bunny_as_object(parent->obj);
    ObjString* key = gc_string(vm, name, strlen(name));
    obj_set(parent_obj, bunny_str(key), mod_val);
  }
  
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
  
  if (!bunny_is_nil(m->obj)) {
    ObjObject* mod_obj = bunny_as_object(m->obj);
    ObjCFunc* fn_obj = gc_cfunc(vm, fn, f->path);
    ObjString* key = gc_string(vm, name, strlen(name));
    obj_set(mod_obj, bunny_str(key), bunny_cfunc(fn_obj));
  }
}

static InstrLoc current_emit_loc = {0, 0};

static inline void emit_set_loc(int line, int col) {
  current_emit_loc.line = line;
  current_emit_loc.col = col;
}

static inline void emit(VM* vm, Opcode op, int64_t operand) {
  if (vm->code_size >= vm->code_cap) {
    vm_error(vm, "bytecode buffer overflow (cap=%d)", vm->code_cap);
    return;
  }
  vm->code[vm->code_size].op = op;
  vm->code[vm->code_size].operand = operand;
  vm->code[vm->code_size].loc = current_emit_loc;
  vm->code_size++;
}

int find_param(Function* func, const char* name) {
  if (!func) return -1;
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
  strtab_free(&vm->strings);
  gc_free_all(&vm->gc);
  arena_free(&vm->arena);
  
  free(vm->stack);
  free(vm->call_stack);
  free(vm);
}

#endif
