#ifndef RUNTIME_H
#define RUNTIME_H

#include "lexer.h"
#include "parser.h"
#include "ast.h"
#include "vm.h"
#include "codegen.h"

typedef struct {
  char *source;
  Lexer *lex;
  ASTNode *ast;
  ASTStats stats;
  VM *vm;
} Runtime;

static inline Runtime runtime_create(char *source) {
  Lexer *lex = lexer_create(source);
  ASTNode *ast = parse_program_ast(lex);
  ASTStats stats = ast_analyze(ast);
  
  Runtime rt = {
    .source = source,
    .lex = lex,
    .ast = ast,
    .stats = stats,
    .vm = vm_create(stats.code_size, stats.max_stack)
  };
  
  codegen_program(rt.vm, rt.ast);
  return rt;
}

static inline void runtime_free(Runtime *rt) {
  ast_free(rt->ast);
  lexer_free(rt->lex);
  vm_free(rt->vm);
  free(rt->source);
}

static const struct {
  Runtime (*create)(char *source);
  void (*free)(Runtime *rt);
  void (*run)(VM *vm);
} Bunny = {
  .create = runtime_create,
  .free = runtime_free,
  .run = run_vm
};

#endif
