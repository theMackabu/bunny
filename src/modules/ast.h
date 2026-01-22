#ifndef AST_H
#define AST_H

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "utils.h"

typedef enum {
  NODE_PROGRAM,
  NODE_FUNC_DEF,
  NODE_RETURN,
  NODE_CALL,
  NODE_BINARY,
  NODE_NUMBER,
  NODE_IDENT,
  NODE_EXPR_STMT
} NodeType;

typedef struct ASTNode ASTNode;

typedef struct {
  ASTNode** items;
  int count;
  int cap;
} NodeList;

typedef struct {
  char* name;
  char** params;
  ASTNode* body;
  int param_count;
} FuncDefNode;

typedef struct {
  ASTNode* expr;
} ReturnNode;

typedef struct {
  char* name;
  NodeList args;
} CallNode;

typedef struct {
  ASTNode* left;
  ASTNode* right;
  char op;
} BinaryNode;

struct ASTNode {
  NodeType type;
  union {
    NodeList program;
    FuncDefNode func_def;
    ReturnNode ret;
    CallNode call;
    BinaryNode binary;
    int number;
    char* ident;
    ASTNode* expr_stmt;
  } as;
};

static void node_list_init(NodeList* list) {
  list->cap = 8;
  list->count = 0;
  list->items = malloc(sizeof(ASTNode*) * list->cap);
}

static void node_list_push(NodeList* list, ASTNode* node) {
  if (list->count >= list->cap) {
    list->cap *= 2;
    list->items = realloc(list->items, sizeof(ASTNode*) * list->cap);
  }
  list->items[list->count++] = node;
}

static ASTNode* ast_alloc(NodeType type) {
  ASTNode* node = calloc(1, sizeof(ASTNode));
  node->type = type;
  return node;
}

static void ast_free(ASTNode* node);

static void node_list_free(NodeList* list) {
  for (int i = 0; i < list->count; i++) {
    ast_free(list->items[i]);
  }
  free(list->items);
}

static void ast_free(ASTNode* node) {
  if (!node) return;
  
  static void* dispatch[] = {
    [NODE_PROGRAM] = &&free_program,
    [NODE_FUNC_DEF] = &&free_func_def,
    [NODE_RETURN] = &&free_return,
    [NODE_CALL] = &&free_call,
    [NODE_BINARY] = &&free_binary,
    [NODE_IDENT] = &&free_ident,
    [NODE_EXPR_STMT] = &&free_expr_stmt,
    [NODE_NUMBER] = &&done
  };

  goto *dispatch[node->type];

  free_program: {
    node_list_free(&node->as.program);
    goto done;
  }

  free_func_def: {
    free(node->as.func_def.name);
    range(i, node->as.func_def.param_count)
      free(node->as.func_def.params[i]);
    free(node->as.func_def.params);
    ast_free(node->as.func_def.body);
    goto done;
  }

  free_return: {
    ast_free(node->as.ret.expr);
    goto done;
  }

  free_call: {
    free(node->as.call.name);
    node_list_free(&node->as.call.args);
    goto done;
  }

  free_binary: {
    ast_free(node->as.binary.left);
    ast_free(node->as.binary.right);
    goto done;
  }

  free_ident: {
    free(node->as.ident);
    goto done;
  }

  free_expr_stmt: {
    ast_free(node->as.expr_stmt);
    goto done;
  }

  done:
  free(node);
}

typedef struct {
  int code_size;
  int max_stack;
} ASTStats;

static int ast_count_instructions(ASTNode* node);
static int ast_expr_stack_depth(ASTNode* node);

static int ast_expr_stack_depth(ASTNode* node) {
  if (!node) return 0;
  
  static void* dispatch[] = {
    [NODE_NUMBER] = &&depth_one,
    [NODE_IDENT] = &&depth_one,
    [NODE_BINARY] = &&depth_binary,
    [NODE_CALL] = &&depth_call,
    [NODE_PROGRAM] = &&depth_zero,
    [NODE_FUNC_DEF] = &&depth_zero,
    [NODE_RETURN] = &&depth_zero,
    [NODE_EXPR_STMT] = &&depth_zero
  };

  goto *dispatch[node->type];

  depth_one: {
    return 1;
  }

  depth_binary: {
    int left = ast_expr_stack_depth(node->as.binary.left);
    int right = ast_expr_stack_depth(node->as.binary.right);
    return (left > right + 1) ? left : right + 1;
  }

  depth_call: {
    int max = 0;
    each(i, &node->as.call.args) {
      int depth = ast_expr_stack_depth(node->as.call.args.items[i]) + i;
      if (depth > max) max = depth;
    }
    return max > 1 ? max : 1;
  }

  depth_zero: {
    return 0;
  }
}

static int ast_count_instructions(ASTNode* node) {
  if (!node) return 0;
  int count = 0;
  
  static void* dispatch[] = {
    [NODE_PROGRAM] = &&count_program,
    [NODE_FUNC_DEF] = &&count_func_def,
    [NODE_RETURN] = &&count_return,
    [NODE_EXPR_STMT] = &&count_expr_stmt,
    [NODE_NUMBER] = &&count_one,
    [NODE_IDENT] = &&count_one,
    [NODE_BINARY] = &&count_binary,
    [NODE_CALL] = &&count_call
  };

  goto *dispatch[node->type];

  count_program: {
    each(i, &node->as.program)
      count += ast_count_instructions(node->as.program.items[i]);
    return count + 1;
  }

  count_func_def: {
    return ast_count_instructions(node->as.func_def.body);
  }

  count_return: {
    return ast_count_instructions(node->as.ret.expr) + 1;
  }

  count_expr_stmt: {
    return ast_count_instructions(node->as.expr_stmt);
  }

  count_one: {
    return 1;
  }

  count_binary: {
    count += ast_count_instructions(node->as.binary.left);
    count += ast_count_instructions(node->as.binary.right);
    return count + 1;
  }

  count_call: {
    each(i, &node->as.call.args)
      count += ast_count_instructions(node->as.call.args.items[i]);
    return count + 1;
  }
}

static int ast_max_stack_depth(ASTNode* node) {
  if (!node) return 0;
  int max = 0;
  
  static void* dispatch[] = {
    [NODE_PROGRAM] = &&max_program,
    [NODE_FUNC_DEF] = &&max_func_def,
    [NODE_RETURN] = &&max_return,
    [NODE_EXPR_STMT] = &&max_expr_stmt,
    [NODE_NUMBER] = &&max_expr,
    [NODE_IDENT] = &&max_expr,
    [NODE_BINARY] = &&max_expr,
    [NODE_CALL] = &&max_expr
  };

  goto *dispatch[node->type];

  max_program: {
    each(i, &node->as.program) {
      int depth = ast_max_stack_depth(node->as.program.items[i]);
      if (depth > max) max = depth;
    }
    return max;
  }

  max_func_def: {
    return node->as.func_def.param_count + ast_max_stack_depth(node->as.func_def.body);
  }

  max_return: {
    return ast_expr_stack_depth(node->as.ret.expr);
  }

  max_expr_stmt: {
    return ast_expr_stack_depth(node->as.expr_stmt);
  }

  max_expr: {
    return ast_expr_stack_depth(node);
  }
}

static ASTStats ast_analyze(ASTNode* ast) {
  ASTStats stats;
  stats.code_size = ast_count_instructions(ast);
  stats.max_stack = ast_max_stack_depth(ast);
  // add padding for safety
  stats.code_size += 16;
  stats.max_stack = (stats.max_stack < 64) ? 64 : stats.max_stack * 2;
  return stats;
}

static void ast_print(ASTNode* node, int indent) {
  if (!node) return;
  
  range(i, indent) printf("  ");
  
  static void* dispatch[] = {
    [NODE_PROGRAM] = &&print_program,
    [NODE_FUNC_DEF] = &&print_func_def,
    [NODE_RETURN] = &&print_return,
    [NODE_CALL] = &&print_call,
    [NODE_BINARY] = &&print_binary,
    [NODE_NUMBER] = &&print_number,
    [NODE_IDENT] = &&print_ident,
    [NODE_EXPR_STMT] = &&print_expr_stmt
  };

  goto *dispatch[node->type];

  print_program: {
    printf("Program\n");
    each(i, &node->as.program)
      ast_print(node->as.program.items[i], indent + 1);
    goto done;
  }

  print_func_def: {
    printf("FuncDef: %s(", node->as.func_def.name);
    range(i, node->as.func_def.param_count)
      printf("%s%s", node->as.func_def.params[i], 
           i < node->as.func_def.param_count - 1 ? ", " : "");
    printf(")\n");
    ast_print(node->as.func_def.body, indent + 1);
    goto done;
  }

  print_return: {
    printf("Return\n");
    ast_print(node->as.ret.expr, indent + 1);
    goto done;
  }

  print_call: {
    printf("Call: %s\n", node->as.call.name);
    each(i, &node->as.call.args)
      ast_print(node->as.call.args.items[i], indent + 1);
    goto done;
  }

  print_binary: {
    printf("Binary: %c\n", node->as.binary.op);
    ast_print(node->as.binary.left, indent + 1);
    ast_print(node->as.binary.right, indent + 1);
    goto done;
  }

  print_number: {
    printf("Number: %d\n", node->as.number);
    goto done;
  }

  print_ident: {
    printf("Ident: %s\n", node->as.ident);
    goto done;
  }

  print_expr_stmt: {
    printf("ExprStmt\n");
    ast_print(node->as.expr_stmt, indent + 1);
    goto done;
  }

  done:;
}

#endif
