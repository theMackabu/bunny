#ifndef AST_H
#define AST_H

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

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
  int param_count;
  ASTNode* body;
} FuncDefNode;

typedef struct {
  ASTNode* expr;
} ReturnNode;

typedef struct {
  char* name;
  NodeList args;
} CallNode;

typedef struct {
  char op;
  ASTNode* left;
  ASTNode* right;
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
  switch (node->type) {
    case NODE_PROGRAM:
      node_list_free(&node->as.program);
      break;
    case NODE_FUNC_DEF:
      free(node->as.func_def.name);
      for (int i = 0; i < node->as.func_def.param_count; i++) {
        free(node->as.func_def.params[i]);
      }
      free(node->as.func_def.params);
      ast_free(node->as.func_def.body);
      break;
    case NODE_RETURN:
      ast_free(node->as.ret.expr);
      break;
    case NODE_CALL:
      free(node->as.call.name);
      node_list_free(&node->as.call.args);
      break;
    case NODE_BINARY:
      ast_free(node->as.binary.left);
      ast_free(node->as.binary.right);
      break;
    case NODE_IDENT:
      free(node->as.ident);
      break;
    case NODE_EXPR_STMT:
      ast_free(node->as.expr_stmt);
      break;
    case NODE_NUMBER:
      break;
  }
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
  switch (node->type) {
    case NODE_NUMBER:
    case NODE_IDENT:
      return 1;
    case NODE_BINARY: {
      int left = ast_expr_stack_depth(node->as.binary.left);
      int right = ast_expr_stack_depth(node->as.binary.right);
      return (left > right + 1) ? left : right + 1;
    }
    case NODE_CALL: {
      int max = 0;
      for (int i = 0; i < node->as.call.args.count; i++) {
        int depth = ast_expr_stack_depth(node->as.call.args.items[i]) + i;
        if (depth > max) max = depth;
      }
      return max > 1 ? max : 1;
    }
    default:
      return 0;
  }
}

static int ast_count_instructions(ASTNode* node) {
  if (!node) return 0;
  int count = 0;
  
  switch (node->type) {
    case NODE_PROGRAM:
      for (int i = 0; i < node->as.program.count; i++) {
        count += ast_count_instructions(node->as.program.items[i]);
      }
      count += 1; // OP_HALT
      break;
    case NODE_FUNC_DEF:
      count += ast_count_instructions(node->as.func_def.body);
      break;
    case NODE_RETURN:
      count += ast_count_instructions(node->as.ret.expr);
      count += 1; // OP_RETURN
      break;
    case NODE_EXPR_STMT:
      count += ast_count_instructions(node->as.expr_stmt);
      break;
    case NODE_NUMBER:
    case NODE_IDENT:
      count += 1; // OP_CONST or OP_LOAD
      break;
    case NODE_BINARY:
      count += ast_count_instructions(node->as.binary.left);
      count += ast_count_instructions(node->as.binary.right);
      count += 1; // OP_ADD
      break;
    case NODE_CALL:
      for (int i = 0; i < node->as.call.args.count; i++) {
        count += ast_count_instructions(node->as.call.args.items[i]);
      }
      count += 1; // OP_CALL or OP_EXTERN
      break;
  }
  return count;
}

static int ast_max_stack_depth(ASTNode* node) {
  if (!node) return 0;
  int max = 0;
  
  switch (node->type) {
    case NODE_PROGRAM:
      for (int i = 0; i < node->as.program.count; i++) {
        int depth = ast_max_stack_depth(node->as.program.items[i]);
        if (depth > max) max = depth;
      }
      break;
    case NODE_FUNC_DEF: {
      int depth = node->as.func_def.param_count + ast_max_stack_depth(node->as.func_def.body);
      if (depth > max) max = depth;
      break;
    }
    case NODE_RETURN:
      return ast_expr_stack_depth(node->as.ret.expr);
    case NODE_EXPR_STMT:
      return ast_expr_stack_depth(node->as.expr_stmt);
    default:
      return ast_expr_stack_depth(node);
  }
  return max;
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
  
  for (int i = 0; i < indent; i++) printf("  ");
  
  switch (node->type) {
    case NODE_PROGRAM:
      printf("Program\n");
      for (int i = 0; i < node->as.program.count; i++) {
        ast_print(node->as.program.items[i], indent + 1);
      }
      break;
    case NODE_FUNC_DEF:
      printf("FuncDef: %s(", node->as.func_def.name);
      for (int i = 0; i < node->as.func_def.param_count; i++) {
        printf("%s%s", node->as.func_def.params[i], 
             i < node->as.func_def.param_count - 1 ? ", " : "");
      }
      printf(")\n");
      ast_print(node->as.func_def.body, indent + 1);
      break;
    case NODE_RETURN:
      printf("Return\n");
      ast_print(node->as.ret.expr, indent + 1);
      break;
    case NODE_CALL:
      printf("Call: %s\n", node->as.call.name);
      for (int i = 0; i < node->as.call.args.count; i++) {
        ast_print(node->as.call.args.items[i], indent + 1);
      }
      break;
    case NODE_BINARY:
      printf("Binary: %c\n", node->as.binary.op);
      ast_print(node->as.binary.left, indent + 1);
      ast_print(node->as.binary.right, indent + 1);
      break;
    case NODE_NUMBER:
      printf("Number: %d\n", node->as.number);
      break;
    case NODE_IDENT:
      printf("Ident: %s\n", node->as.ident);
      break;
    case NODE_EXPR_STMT:
      printf("ExprStmt\n");
      ast_print(node->as.expr_stmt, indent + 1);
      break;
  }
}

#endif
