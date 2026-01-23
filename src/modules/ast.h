#ifndef AST_H
#define AST_H

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "vm/mem.h"
#include "modules/utils.h"

typedef struct {
  int line;
  int col;
} SrcLoc;

#define NO_LOC ((SrcLoc){0, 0})

typedef enum {
  NODE_PROGRAM,
  NODE_FUNC_DEF,
  NODE_RETURN,
  NODE_CALL,
  NODE_BINARY,
  NODE_NUMBER,
  NODE_STRING,
  NODE_BOOL,
  NODE_IDENT,
  NODE_EXPR_STMT,
  NODE_IF,
  NODE_WHILE,
  NODE_VAR_DECL,
  NODE_ASSIGN,
  NODE_COMPOUND_ASSIGN,
  NODE_INCDEC,
  NODE_ARRAY,
  NODE_INDEX,
  NODE_INDEX_ASSIGN,
  NODE_PROPERTY,
  NODE_OBJECT,
  NODE_PROPERTY_ASSIGN,
  NODE_METHOD_CALL,
  NODE_TEMPLATE_STRING,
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

typedef struct {
  ASTNode* cond;
  ASTNode* then_block;
  ASTNode* else_block;
} IfNode;

typedef struct {
  ASTNode* cond;
  ASTNode* body;
} WhileNode;

typedef struct {
  char* name;
  ASTNode* init;
  int is_const;
} VarDeclNode;

typedef struct {
  char* name;
  ASTNode* value;
} AssignNode;

typedef struct {
  char* name;
  ASTNode* value;
  char op;
} CompoundAssignNode;

typedef struct {
  char* name;
  char op;
  int is_prefix;
} IncDecNode;

typedef struct {
  NodeList items;
} ArrayNode;

typedef struct {
  ASTNode* object;
  ASTNode* index;
} IndexNode;

typedef struct {
  ASTNode* object;
  ASTNode* index;
  ASTNode* value;
} IndexAssignNode;

typedef struct {
  ASTNode* object;
  char* name;
} PropertyNode;

typedef struct {
  NodeList keys;
  NodeList values;
} ObjectNode;

typedef struct {
  ASTNode* object;
  char* name;
  ASTNode* value;
} PropertyAssignNode;

typedef struct {
  ASTNode* object;
  NodeList args;
} MethodCallNode;

typedef struct {
  NodeList parts;
} TemplateStringNode;

struct ASTNode {
  NodeType type;
  SrcLoc loc;
  union {
    NodeList program;
    FuncDefNode func_def;
    ReturnNode ret;
    CallNode call;
    BinaryNode binary;
    IfNode if_stmt;
    WhileNode while_stmt;
    VarDeclNode var_decl;
    AssignNode assign;
    CompoundAssignNode compound_assign;
    IncDecNode incdec;
    ArrayNode array;
    IndexNode index;
    IndexAssignNode index_assign;
    PropertyNode property;
    ObjectNode object;
    PropertyAssignNode prop_assign;
    MethodCallNode method_call;
    TemplateStringNode template_string;
    int number;
    char* string;
    int boolean;
    char* ident;
    ASTNode* expr_stmt;
  } as;
};

static inline void node_list_init(Arena* a, NodeList* list) {
  list->cap = 8;
  list->count = 0;
  list->items = ARENA_NEW_N(a, ASTNode*, 8);
}

static inline void node_list_push(Arena* a, NodeList* list, ASTNode* node) {
  if (list->count >= list->cap) {
    int new_cap = list->cap * 2;
    list->items = ARENA_GROW(a, list->items, list->count, new_cap, ASTNode*);
    list->cap = new_cap;
  }
  list->items[list->count++] = node;
}

static inline ASTNode* ast_alloc(Arena* a, NodeType type) {
  ASTNode* node = ARENA_NEW(a, ASTNode);
  memset(node, 0, sizeof(ASTNode));
  node->type = type;
  node->loc = NO_LOC;
  return node;
}

static inline ASTNode* ast_alloc_loc(Arena* a, NodeType type, SrcLoc loc) {
  ASTNode* node = ARENA_NEW(a, ASTNode);
  memset(node, 0, sizeof(ASTNode));
  node->type = type;
  node->loc = loc;
  return node;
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
    [NODE_STRING] = &&depth_one,
    [NODE_BOOL] = &&depth_one,
    [NODE_IDENT] = &&depth_one,
    [NODE_BINARY] = &&depth_binary,
    [NODE_CALL] = &&depth_call,
    [NODE_PROGRAM] = &&depth_zero,
    [NODE_FUNC_DEF] = &&depth_zero,
    [NODE_RETURN] = &&depth_zero,
    [NODE_EXPR_STMT] = &&depth_zero,
    [NODE_IF] = &&depth_zero,
    [NODE_WHILE] = &&depth_zero,
    [NODE_VAR_DECL] = &&depth_zero,
    [NODE_ASSIGN] = &&depth_one,
    [NODE_COMPOUND_ASSIGN] = &&depth_one,
    [NODE_INCDEC] = &&depth_one,
    [NODE_ARRAY] = &&depth_array,
    [NODE_INDEX] = &&depth_index,
    [NODE_INDEX_ASSIGN] = &&depth_index_assign,
    [NODE_PROPERTY] = &&depth_property,
    [NODE_OBJECT] = &&depth_object,
    [NODE_PROPERTY_ASSIGN] = &&depth_prop_assign,
    [NODE_METHOD_CALL] = &&depth_method_call,
    [NODE_TEMPLATE_STRING] = &&depth_template,
  };

  goto *dispatch[node->type];

  depth_one: {
    return 1;
  }
  
  depth_template: {
    int max = 1;
    each(i, &node->as.template_string.parts) {
      int depth = ast_expr_stack_depth(node->as.template_string.parts.items[i]) + i;
      if (depth > max) max = depth;
    }
    return max;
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
  
  depth_array: {
    int max = 0;
    each(i, &node->as.array.items) {
      int depth = ast_expr_stack_depth(node->as.array.items.items[i]) + i;
      if (depth > max) max = depth;
    }
    return max > 1 ? max : 1;
  }
  
  depth_index: {
    int obj = ast_expr_stack_depth(node->as.index.object);
    int idx = ast_expr_stack_depth(node->as.index.index);
    return (obj > idx + 1) ? obj : idx + 1;
  }
  
  depth_index_assign: {
    int obj = ast_expr_stack_depth(node->as.index_assign.object);
    int idx = ast_expr_stack_depth(node->as.index_assign.index);
    int val = ast_expr_stack_depth(node->as.index_assign.value);
    int max = obj;
    if (idx + 1 > max) max = idx + 1;
    if (val + 2 > max) max = val + 2;
    return max;
  }
  
  depth_property: {
    return ast_expr_stack_depth(node->as.property.object);
  }
  
  depth_object: {
    int max = 0;
    each(i, &node->as.object.values) {
      int depth = ast_expr_stack_depth(node->as.object.values.items[i]) + i * 2;
      if (depth > max) max = depth;
    }
    return max > 1 ? max : 1;
  }
  
  depth_prop_assign: {
    int obj = ast_expr_stack_depth(node->as.prop_assign.object);
    int val = ast_expr_stack_depth(node->as.prop_assign.value);
    return (obj > val + 1) ? obj : val + 1;
  }
  
  depth_method_call: {
    int max = ast_expr_stack_depth(node->as.method_call.object);
    each(i, &node->as.method_call.args) {
      int depth = ast_expr_stack_depth(node->as.method_call.args.items[i]) + i + 1;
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
    [NODE_STRING] = &&count_one,
    [NODE_BOOL] = &&count_one,
    [NODE_IDENT] = &&count_one,
    [NODE_BINARY] = &&count_binary,
    [NODE_CALL] = &&count_call,
    [NODE_IF] = &&count_if,
    [NODE_WHILE] = &&count_while,
    [NODE_VAR_DECL] = &&count_var_decl,
    [NODE_ASSIGN] = &&count_assign,
    [NODE_COMPOUND_ASSIGN] = &&count_compound_assign,
    [NODE_INCDEC] = &&count_incdec,
    [NODE_ARRAY] = &&count_array,
    [NODE_INDEX] = &&count_index,
    [NODE_INDEX_ASSIGN] = &&count_index_assign,
    [NODE_PROPERTY] = &&count_property,
    [NODE_OBJECT] = &&count_object,
    [NODE_PROPERTY_ASSIGN] = &&count_prop_assign,
    [NODE_METHOD_CALL] = &&count_method_call,
    [NODE_TEMPLATE_STRING] = &&count_template,
  };

  goto *dispatch[node->type];

  count_template: {
    each(i, &node->as.template_string.parts)
      count += ast_count_instructions(node->as.template_string.parts.items[i]);
    return count + 1;
  }

  count_program: {
    each(i, &node->as.program)
      count += ast_count_instructions(node->as.program.items[i]);
    return count + 1;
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
  
  count_if: {
    count += ast_count_instructions(node->as.if_stmt.cond);
    count += ast_count_instructions(node->as.if_stmt.then_block);
    if (node->as.if_stmt.else_block)
      count += ast_count_instructions(node->as.if_stmt.else_block);
    return count + 3;
  }
  
  count_while: {
    count += ast_count_instructions(node->as.while_stmt.cond);
    count += ast_count_instructions(node->as.while_stmt.body);
    return count + 3;
  }
  
  count_var_decl: {
    if (node->as.var_decl.init)
      count += ast_count_instructions(node->as.var_decl.init);
    return count + 1;
  }
  
  count_assign: return ast_count_instructions(node->as.assign.value) + 1;
  count_func_def: return ast_count_instructions(node->as.func_def.body);
  count_return: return ast_count_instructions(node->as.ret.expr) + 1;
  count_expr_stmt: return ast_count_instructions(node->as.expr_stmt);
  count_compound_assign: return ast_count_instructions(node->as.compound_assign.value) + 3;
  
  count_one: return 1;
  count_incdec: return 4;
  
  count_array: {
    each(i, &node->as.array.items)
      count += ast_count_instructions(node->as.array.items.items[i]);
    return count + 1;
  }
  
  count_index: {
    count += ast_count_instructions(node->as.index.object);
    count += ast_count_instructions(node->as.index.index);
    return count + 1;
  }
  
  count_index_assign: {
    count += ast_count_instructions(node->as.index_assign.object);
    count += ast_count_instructions(node->as.index_assign.index);
    count += ast_count_instructions(node->as.index_assign.value);
    return count + 1;
  }
  
  count_property: {
    return ast_count_instructions(node->as.property.object) + 2;
  }
  
  count_object: {
    each(i, &node->as.object.values) {
      count += ast_count_instructions(node->as.object.keys.items[i]);
      count += ast_count_instructions(node->as.object.values.items[i]);
      count += 1;
    }
    return count + 1;
  }
  
  count_prop_assign: {
    count += ast_count_instructions(node->as.prop_assign.object);
    count += ast_count_instructions(node->as.prop_assign.value);
    return count + 2;
  }
  
  count_method_call: {
    count += ast_count_instructions(node->as.method_call.object);
    each(i, &node->as.method_call.args) {
      count += ast_count_instructions(node->as.method_call.args.items[i]);
    }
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
    [NODE_STRING] = &&max_expr,
    [NODE_BOOL] = &&max_expr,
    [NODE_IDENT] = &&max_expr,
    [NODE_BINARY] = &&max_expr,
    [NODE_CALL] = &&max_expr,
    [NODE_IF] = &&max_if,
    [NODE_WHILE] = &&max_while,
    [NODE_VAR_DECL] = &&max_var_decl,
    [NODE_ASSIGN] = &&max_expr,
    [NODE_COMPOUND_ASSIGN] = &&max_compound_assign,
    [NODE_INCDEC] = &&max_incdec,
    [NODE_ARRAY] = &&max_expr,
    [NODE_INDEX] = &&max_expr,
    [NODE_INDEX_ASSIGN] = &&max_index_assign,
    [NODE_PROPERTY] = &&max_expr,
    [NODE_OBJECT] = &&max_expr,
    [NODE_PROPERTY_ASSIGN] = &&max_prop_assign,
    [NODE_METHOD_CALL] = &&max_expr,
    [NODE_TEMPLATE_STRING] = &&max_expr,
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
  
  max_if: {
    int cond = ast_expr_stack_depth(node->as.if_stmt.cond);
    int then_d = ast_max_stack_depth(node->as.if_stmt.then_block);
    int else_d = node->as.if_stmt.else_block ? ast_max_stack_depth(node->as.if_stmt.else_block) : 0;
    int body_max = then_d > else_d ? then_d : else_d;
    return cond > body_max ? cond : body_max;
  }
  
  max_while: {
    int cond = ast_expr_stack_depth(node->as.while_stmt.cond);
    int body = ast_max_stack_depth(node->as.while_stmt.body);
    return cond > body ? cond : body;
  }
  
  max_var_decl: {
    return node->as.var_decl.init ? ast_expr_stack_depth(node->as.var_decl.init) : 0;
  }
  
  max_compound_assign: {
    int expr = node->as.compound_assign.value ? ast_expr_stack_depth(node->as.compound_assign.value) : 0;
    return expr > 2 ? expr : 2;
  }
  
  max_incdec: {
    return 2;
  }
  
  max_index_assign: {
    int obj = ast_expr_stack_depth(node->as.index_assign.object);
    int idx = ast_expr_stack_depth(node->as.index_assign.index);
    int val = ast_expr_stack_depth(node->as.index_assign.value);
    int m = obj;
    if (idx + 1 > m) m = idx + 1;
    if (val + 2 > m) m = val + 2;
    return m > 3 ? m : 3;
  }
  
  max_prop_assign: {
    int obj = ast_expr_stack_depth(node->as.prop_assign.object);
    int val = ast_expr_stack_depth(node->as.prop_assign.value);
    int m = obj > val + 1 ? obj : val + 1;
    return m > 2 ? m : 2;
  }
}

ASTStats ast_analyze(ASTNode* ast) {
  int code = ast_count_instructions(ast) + 16;
  int stack = ast_max_stack_depth(ast);
  return (ASTStats){
    .code_size = code,
    .max_stack = stack < 64 ? 64 : stack * 2
  };
}

#endif
