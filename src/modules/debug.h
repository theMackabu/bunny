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
    [NODE_STRING] = &&ast_string,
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

  ast_string: {
    printf("String: \"%s\"\n", node->as.string);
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
  static const char* names[] = {"CONST", "STRING", "LOAD", "ADD", "CALL", "RETURN", "EXTERN", "HALT"};
  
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

static void print_gc(VM* vm) {
  printf("gc:\n");
  printf("  bytes_allocated: %zu\n", vm->gc.bytes_allocated);
  printf("  next_gc: %zu\n", vm->gc.next_gc);
  
  int obj_count = 0, strings = 0, arrays = 0;
  Obj* obj = vm->gc.objects;
  while (obj) {
    obj_count++;
    if (obj->type == OBJ_STRING) strings++;
    else if (obj->type == OBJ_ARRAY) arrays++;
    obj = obj->next;
  }
  printf("  objects: %d (strings=%d, arrays=%d)\n\n", obj_count, strings, arrays);
}

static void print_arena(Arena* a, const char* name) {
  int block_count = 0;
  size_t total_cap = 0, total_used = 0;
  ArenaBlock* block = a->head;
  
  while (block) {
    block_count++;
    total_cap += block->cap;
    total_used += block->used;
    block = block->next;
  }
  
  printf(
  "%s arena: %d blocks, %zu/%zu bytes (%.1f%%)\n", 
      name, block_count, total_used, total_cap, 
      total_cap ? (100.0 * total_used / total_cap) : 0
 );
}

static inline void print_debug(const char* source, ASTNode* ast, ASTStats stats, VM* vm, double startup_ms) {
  printf("startup: %.3fms\n\n", startup_ms);
  printf("source:\n%s\n\n", source);
  printf("ast (code_cap=%d, stack_cap=%d):\n", stats.code_size, stats.max_stack);
  
  ast_print(ast, 0);
  print_bytecode(vm);
  print_arena(&vm->arena, "vm");
  print_gc(vm);
}

#endif
