#ifndef RUNTIME_H
#define RUNTIME_H

#include "lexer.h"
#include "parser.h"
#include "ast.h"
#include "codegen.h"
#include "debug.h"

#include "vm/ops.h"
#include "vm/run.h"

class BunnyRuntime {
private:
  struct {
    char *source;
    Lexer *lex;
    ASTNode *ast;
    VM *vm;
    ASTStats stats;
    Arena parse_arena;
    double start_time;
    double exec_start;
  } runtime;

public:
  enum Result { OK, ERR };

  BunnyRuntime() {
    runtime = {0};
    arena_init(&runtime.parse_arena, 4096);
    runtime.start_time = get_time_ms();
  }

  ~BunnyRuntime() {
    dispose();
  }

  Module* init(char *source) {
    runtime.source = source;
    runtime.lex = lexer_create(&runtime.parse_arena, source);
    runtime.ast = parse_program_ast(runtime.lex);
    runtime.stats = ast_analyze(runtime.ast);
    runtime.vm = vm_create(runtime.stats.code_size, runtime.stats.max_stack, &runtime.parse_arena);
    return &runtime.vm->root;
  }

  Module* root() {
    return &runtime.vm->root;
  }

  Module* module(Module* parent, const char* name) {
    return vm_module(runtime.vm, parent, name);
  }

  Module* def(Module* parent, const char* name) {
    Module* m = module(parent, name);
    global(name, m->obj);
    return m;
  }

  void fn(Module* m, const char* name, cfunc_fn fn) {
    vm_fn(runtime.vm, m, name, fn);
  }

  Result compile() {
    if (runtime.lex->error) {
      fprintf(stderr, "syntax error: %s\n", runtime.lex->error);
      return ERR;
    }
    codegen_program(runtime.vm, runtime.ast);
    if (runtime.vm->error) {
      fprintf(stderr, "compile error: %s\n", runtime.vm->error);
      return ERR;
    }
    return OK;
  }

  Result run() {
    run_vm(runtime.vm);
    if (runtime.vm->error) {
      fprintf(stderr, "runtime error: %s\n", runtime.vm->error);
      return ERR;
    }
    return OK;
  }

  void dispose() {
    if (!runtime.vm) return;
    arena_free(&runtime.parse_arena);
    vm_free(runtime.vm);
    if (runtime.source) ::free(runtime.source);
    runtime = {0};
  }

  void debug_pre() {
    double startup_ms = runtime.start_time > 0 ? get_time_ms() - runtime.start_time : 0;
    print_debug_pre(runtime.source, runtime.ast, runtime.stats, runtime.vm, startup_ms);
    runtime.exec_start = get_time_ms();
  }
  
  void debug_post() {
    double exec_ms = get_time_ms() - runtime.exec_start;
    print_debug_post(runtime.vm, exec_ms);
  }

  void global(const char* name, bunny_t val) {
    vm_global(runtime.vm, name, val);
  }

  bunny_t module_obj(Module* m) {
    return m->obj;
  }
};

#endif
