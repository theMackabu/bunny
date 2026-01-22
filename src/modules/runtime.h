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
} Runtime;

static double bunny_start_time = 0;
static Runtime bunny_runtime = {0};
static Runtime *const rt = &bunny_runtime;

static inline void bunny_init(char *source) {
  Lexer *lex = lexer_create(source);
  ASTNode *ast = parse_program_ast(lex);
  ASTStats stats = ast_analyze(ast);
  
  *rt = (Runtime){
    .source = source,
    .lex = lex,
    .ast = ast,
    .vm = vm_create(stats.code_size, stats.max_stack),
    .stats = stats
  };
}

static inline void bunny_register(const char* name, ExternFn fn) {
  vm_register(rt->vm, name, fn);
}

static inline void bunny_compile(void) {
  codegen_program(rt->vm, rt->ast);
}

static inline void bunny_run(void) {
  run_vm(rt->vm);
}

static inline void bunny_free(void) {
  ast_free(rt->ast);
  lexer_free(rt->lex);
  vm_free(rt->vm);
  free(rt->source);
  *rt = (Runtime){0};
}

static inline void bunny_debug(void) {
  double startup_ms = bunny_start_time > 0 ? get_time_ms() - bunny_start_time : 0;
  print_debug(rt->source, rt->ast, rt->stats, rt->vm, startup_ms);
}

static const struct {
  void (*init)(char *source);
  void (*register_fn)(const char* name, ExternFn fn);
  void (*compile)(void);
  void (*run)(void);
  void (*free)(void);
  void (*debug)(void);
  double *start_time;
} Bunny = {
  .init = bunny_init,
  .register_fn = bunny_register,
  .compile = bunny_compile,
  .run = bunny_run,
  .free = bunny_free,
  .debug = bunny_debug,
  .start_time = &bunny_start_time
};

#endif
