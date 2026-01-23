#ifndef RUNTIME_H
#define RUNTIME_H

#include "lexer.h"
#include "parser.h"
#include "ast.h"
#include "codegen.h"
#include "debug.h"

#include "vm/ops.h"
#include "vm/run.h"

typedef struct {
  char *source;
  Lexer *lex;
  ASTNode *ast;
  VM *vm;
  ASTStats stats;
  Arena parse_arena;
} Runtime;

static double bunny_start_time = 0;
static Runtime bunny_runtime = {0};
static Runtime *const rt = &bunny_runtime;

static inline Module* bunny_init(char *source) {
  *rt = (Runtime){0};
  arena_init(&rt->parse_arena, 4096);
  
  rt->source = source;
  rt->lex = lexer_create(&rt->parse_arena, source);
  rt->ast = parse_program_ast(rt->lex);
  rt->stats = ast_analyze(rt->ast);
  rt->vm = vm_create(rt->stats.code_size, rt->stats.max_stack, &rt->parse_arena);
  
  return &rt->vm->root;
}

static inline Module* bunny_module(Module* parent, const char* name) {
  return vm_module(rt->vm, parent, name);
}

static inline void bunny_fn(Module* m, const char* name, cfunc_fn fn) {
  vm_fn(rt->vm, m, name, fn);
}

static inline Module* bunny_root(void) {
  return &rt->vm->root;
}

static inline int bunny_compile(void) {
  if (rt->lex->error) {
    fprintf(stderr, "syntax error: %s\n", rt->lex->error); return 0;
  }
  codegen_program(rt->vm, rt->ast);
  if (rt->vm->error) {
    fprintf(stderr, "compile error: %s\n", rt->vm->error); return 0;
  }
  return 1;
}

static inline int bunny_run(void) {
  run_vm(rt->vm);
  if (rt->vm->error) {
    fprintf(stderr, "runtime error: %s\n", rt->vm->error); return 0;
  }
  return 1;
}

static inline void bunny_free(void) {
  arena_free(&rt->parse_arena);
  vm_free(rt->vm);
  free(rt->source);
  *rt = (Runtime){0};
}

static inline void bunny_debug(void) {
  double startup_ms = bunny_start_time > 0 ? get_time_ms() - bunny_start_time : 0;
  print_debug(rt->source, rt->ast, rt->stats, rt->vm, startup_ms);
}

static inline bunny_t bunny_string_val(VM* vm, const char* str) {
  return bunny_str(gc_string(vm, str, strlen(str)));
}

static inline bunny_t bunny_array_val(VM* vm, int cap) {
  return bunny_arr(gc_array(vm, cap));
}

static inline bunny_t bunny_object_val(VM* vm, int cap) {
  return bunny_obj((Obj*)gc_object(vm, cap));
}

static inline void bunny_array_push_val(bunny_t arr, bunny_t val) {
  ObjArray* a = bunny_as_arr(arr);
  if (a) gc_array_push(a, val);
}

static inline void bunny_object_set_val(bunny_t obj, bunny_t key, bunny_t val) {
  ObjObject* o = bunny_as_object(obj);
  if (o) obj_set(o, key, val);
}

static inline bunny_t bunny_object_get_val(bunny_t obj, bunny_t key) {
  ObjObject* o = bunny_as_object(obj);
  return o ? obj_get(o, key) : bunny_nil();
}

static inline void bunny_global_val(const char* name, bunny_t val) {
  vm_global(rt->vm, name, val);
}

static inline bunny_t bunny_module_obj(Module* m) {
  return m->obj;
}

static const struct {
  Module* (*init)(char *source);
  Module* (*root)(void);
  Module* (*module)(Module* parent, const char* name);
  void (*fn)(Module* m, const char* name, cfunc_fn fn);
  int (*compile)(void);
  int (*run)(void);
  void (*free)(void);
  void (*debug)(void);
  bunny_t (*call)(VM* vm, const char* path, bunny_t* args, int argc);
  bunny_t (*error)(VM* vm, const char* msg);
  bunny_t (*nil)(void);
  bunny_t (*num)(double v);
  bunny_t (*string)(VM* vm, const char* str);
  bunny_t (*array)(VM* vm, int cap);
  bunny_t (*object)(VM* vm, int cap);
  void (*push)(bunny_t arr, bunny_t val);
  void (*set)(bunny_t obj, bunny_t key, bunny_t val);
  bunny_t (*get)(bunny_t obj, bunny_t key);
  void (*global)(const char* name, bunny_t val);
  bunny_t (*module_obj)(Module* m);
  double *start_time;
} Bunny = {
  .init = bunny_init,
  .root = bunny_root,
  .module = bunny_module,
  .fn = bunny_fn,
  .compile = bunny_compile,
  .run = bunny_run,
  .free = bunny_free,
  .debug = bunny_debug,
  .call = bunny_call,
  .error = bunny_error,
  .nil = bunny_nil,
  .num = bunny_num,
  .string = bunny_string_val,
  .array = bunny_array_val,
  .object = bunny_object_val,
  .push = bunny_array_push_val,
  .set = bunny_object_set_val,
  .get = bunny_object_get_val,
  .global = bunny_global_val,
  .module_obj = bunny_module_obj,
  .start_time = &bunny_start_time
};

#endif
