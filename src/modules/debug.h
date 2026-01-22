#ifndef DEBUG_H
#define DEBUG_H

#include <time.h>
#include "ast.h"
#include "vm/types.h"
#include "utils.h"

static inline double get_time_ms(void) {
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return ts.tv_sec * 1000.0 + ts.tv_nsec / 1000000.0;
}

static void ast_print(ASTNode* node, int indent) {
  if (!node) return;
  range(i, indent) printf("  ");
  
  static void* dispatch[] = {
    [NODE_PROGRAM] = &&ast_program,
    [NODE_FUNC_DEF] = &&ast_func_def,
    [NODE_RETURN] = &&ast_return,
    [NODE_CALL] = &&ast_call,
    [NODE_BINARY] = &&ast_binary,
    [NODE_NUMBER] = &&ast_number,
    [NODE_IDENT] = &&ast_ident,
    [NODE_EXPR_STMT] = &&ast_expr_stmt
  };

  goto *dispatch[node->type];

  #define PRINT_CHILD(expr) ast_print(expr, indent + 1)
  #define PRINT_CHILDREN(list) each(i, list) PRINT_CHILD((list)->items[i])

  ast_program: {
    printf("Program\n");
    PRINT_CHILDREN(&node->as.program);
    return;
  }

  ast_func_def: {
    FuncDefNode* fn = &node->as.func_def;
    printf("FuncDef: %s(", fn->name);
    range(i, fn->param_count)
      printf("%s%s", fn->params[i], i < fn->param_count - 1 ? ", " : "");
    printf(")\n");
    PRINT_CHILD(fn->body);
    return;
  }

  ast_return: {
    printf("Return\n");
    PRINT_CHILD(node->as.ret.expr);
    return;
  }

  ast_call: {
    printf("Call: %s\n", node->as.call.name);
    PRINT_CHILDREN(&node->as.call.args);
    return;
  }

  ast_binary: {
    printf("Binary: %c\n", node->as.binary.op);
    PRINT_CHILD(node->as.binary.left);
    PRINT_CHILD(node->as.binary.right);
    return;
  }

  ast_number: {
    printf("Number: %d\n", node->as.number);
    return;
  }

  ast_ident: {
    printf("Ident: %s\n", node->as.ident);
    return;
  }

  ast_expr_stmt: {
    printf("ExprStmt\n");
    PRINT_CHILD(node->as.expr_stmt);
    return;
  }

  #undef PRINT_CHILD
  #undef PRINT_CHILDREN
}

static void print_bytecode(VM* vm) {
  static const char* names[] = {"CONST", "LOAD", "ADD", "CALL", "RETURN", "EXTERN", "HALT"};
  
  printf("\nbytecode:\n");
  range(i, vm->code_size) {
    printf("%3d: %-8s %d (0x%02x 0x%02x)\n", 
    i, names[vm->code[i].op], vm->code[i].operand,
    vm->code[i].op, vm->code[i].operand);
  }

  printf("\nhex dump:\n");
  range(i, vm->code_size) {
    printf("%02x %02x ", vm->code[i].op, vm->code[i].operand);
    if ((i + 1) % 8 == 0) printf("\n");
  }
  
  if (vm->code_size % 8 != 0) printf("\n");
  printf("\n");
}

static inline void print_debug(const char* source, ASTNode* ast, ASTStats stats, VM* vm, double startup_ms) {
  printf("startup: %.3fms\n\n", startup_ms);
  printf("source:\n%s\n\n", source);
  printf("ast (code_cap=%d, stack_cap=%d):\n", stats.code_size, stats.max_stack);
  
  ast_print(ast, 0);
  print_bytecode(vm);
}

#endif
