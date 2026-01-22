#ifndef DEBUG_H
#define DEBUG_H

#include <time.h>
#include "ast.h"
#include "vm.h"

double get_time_ms(void) {
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return ts.tv_sec * 1000.0 + ts.tv_nsec / 1000000.0;
}

void print_debug(const char *source, ASTNode *ast, ASTStats stats, VM *vm, double startup_ms) {
  printf("startup: %.3fms\n\n", startup_ms);
  printf("source:\n%s\n\n", source);
  printf("ast (code_cap=%d, stack_cap=%d):\n", stats.code_size, stats.max_stack);
  ast_print(ast, 0);
  printf("\n");
  print_bytecode(vm);
}

#endif
