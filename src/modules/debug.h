#ifndef DEBUG_H
#define DEBUG_H

#include <time.h>
#include "vm/types.h"

#include "modules/ast.h"
#include "modules/utils.h"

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
    [NODE_BOOL] = &&ast_bool,
    [NODE_IDENT] = &&ast_ident,
    [NODE_EXPR_STMT] = &&ast_expr_stmt,
    [NODE_IF] = &&ast_if,
    [NODE_WHILE] = &&ast_while,
    [NODE_VAR_DECL] = &&ast_var_decl,
    [NODE_ASSIGN] = &&ast_assign,
    [NODE_COMPOUND_ASSIGN] = &&ast_compound_assign,
    [NODE_INCDEC] = &&ast_incdec,
    [NODE_ARRAY] = &&ast_array,
    [NODE_INDEX] = &&ast_index,
    [NODE_INDEX_ASSIGN] = &&ast_index_assign,
    [NODE_PROPERTY] = &&ast_property,
    [NODE_OBJECT] = &&ast_object,
    [NODE_PROPERTY_ASSIGN] = &&ast_prop_assign,
    [NODE_METHOD_CALL] = &&ast_method_call,
    [NODE_TEMPLATE_STRING] = &&ast_template_string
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

  ast_bool: {
    printf("Bool: %s\n", node->as.boolean ? "true" : "false");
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

  ast_if: {
    printf("If\n");
    PRINT_CHILD(node->as.if_stmt.cond);
    PRINT_CHILD(node->as.if_stmt.then_block);
    if (node->as.if_stmt.else_block) PRINT_CHILD(node->as.if_stmt.else_block);
    return;
  }

  ast_while: {
    printf("While\n");
    PRINT_CHILD(node->as.while_stmt.cond);
    PRINT_CHILD(node->as.while_stmt.body);
    return;
  }

  ast_var_decl: {
    printf("VarDecl: %s%s\n", node->as.var_decl.is_const ? "const " : "let ", node->as.var_decl.name);
    if (node->as.var_decl.init) PRINT_CHILD(node->as.var_decl.init);
    return;
  }

  ast_assign: {
    printf("Assign: %s\n", node->as.assign.name);
    PRINT_CHILD(node->as.assign.value);
    return;
  }

  ast_compound_assign: {
    printf("CompoundAssign: %s %c=\n", node->as.compound_assign.name, node->as.compound_assign.op);
    PRINT_CHILD(node->as.compound_assign.value);
    return;
  }

  ast_incdec: {
    printf("IncDec: %s%s\n", node->as.incdec.name, node->as.incdec.op == '+' ? "++" : "--");
    return;
  }

  ast_array: {
    printf("Array\n");
    PRINT_CHILDREN(&node->as.array.items);
    return;
  }

  ast_index: {
    printf("Index\n");
    PRINT_CHILD(node->as.index.object);
    PRINT_CHILD(node->as.index.index);
    return;
  }

  ast_index_assign: {
    printf("IndexAssign\n");
    PRINT_CHILD(node->as.index_assign.object);
    PRINT_CHILD(node->as.index_assign.index);
    PRINT_CHILD(node->as.index_assign.value);
    return;
  }

  ast_property: {
    printf("Property: .%s\n", node->as.property.name);
    PRINT_CHILD(node->as.property.object);
    return;
  }
  
  ast_object: {
    printf("Object\n");
    each(i, &node->as.object.keys) {
      range(j, indent + 1) printf("  ");
      printf("Key:\n");
      PRINT_CHILD(node->as.object.keys.items[i]);
      range(j, indent + 1) printf("  ");
      printf("Value:\n");
      PRINT_CHILD(node->as.object.values.items[i]);
    }
    return;
  }
  
  ast_prop_assign: {
    printf("PropertyAssign: .%s\n", node->as.prop_assign.name);
    PRINT_CHILD(node->as.prop_assign.object);
    PRINT_CHILD(node->as.prop_assign.value);
    return;
  }
  
  ast_method_call: {
    printf("MethodCall\n");
    PRINT_CHILD(node->as.method_call.object);
    PRINT_CHILDREN(&node->as.method_call.args);
    return;
  }
  
  ast_template_string: {
    printf("TemplateString\n");
    PRINT_CHILDREN(&node->as.template_string.parts);
    return;
  }

  #undef PRINT_CHILD
  #undef PRINT_CHILDREN
}

static void print_bytecode(VM* vm) {
  static const char* names[] = {
    [OP_CONST] = "CONST",
    [OP_BOOL] = "BOOL",
    [OP_STR_IMM] = "STR_IMM",
    [OP_LOADK] = "LOADK",
    [OP_LOAD] = "LOAD",
    [OP_STORE] = "STORE",
    [OP_RESERVE] = "RESERVE",
    [OP_ADD] = "ADD",
    [OP_SUB] = "SUB",
    [OP_MUL] = "MUL",
    [OP_DIV] = "DIV",
    [OP_MOD] = "MOD",
    [OP_EQ] = "EQ",
    [OP_LT] = "LT",
    [OP_GT] = "GT",
    [OP_LTEQ] = "LTEQ",
    [OP_GTEQ] = "GTEQ",
    [OP_JMP] = "JMP",
    [OP_JMP_FALSE] = "JMP_FALSE",
    [OP_CALL] = "CALL",
    [OP_RETURN] = "RETURN",
    [OP_EXTERN] = "EXTERN",
    [OP_ARRAY] = "ARRAY",
    [OP_INDEX] = "INDEX",
    [OP_INDEX_SET] = "INDEX_SET",
    [OP_LENGTH] = "LENGTH",
    [OP_OBJECT] = "OBJECT",
    [OP_OBJ_GET] = "OBJ_GET",
    [OP_OBJ_SET] = "OBJ_SET",
    [OP_CALL_VALUE] = "CALL_VAL",
    [OP_LOAD_GLOBAL] = "LOAD_GLB",
    [OP_HALT] = "HALT"
  };
  
  printf("\nbytecode:\n");
  range(i, vm->code_size) {
    printf("%3d: %-8s %lld (0x%02x)\n", 
    i, names[vm->code[i].op], vm->code[i].operand,
    vm->code[i].op);
  }

  printf("\nhex dump:\n");
  range(i, vm->code_size) {
    printf("%02x %016llx ", vm->code[i].op, vm->code[i].operand);
    if ((i + 1) % 4 == 0) printf("\n");
  }
  
  if (vm->code_size % 8 != 0) printf("\n");
  printf("\n");
}

static void print_gc(VM* vm) {
  printf("gc:\n");
  printf("  bytes_allocated: %zu\n", vm->gc.bytes_allocated);
  printf("  next_gc: %zu\n", vm->gc.next_gc);
  
  int obj_count = 0, strings = 0, arrays = 0, objects = 0;
  Obj* obj = vm->gc.objects;
  while (obj) {
    obj_count++;
    if (obj->type == OBJ_STRING) strings++;
    else if (obj->type == OBJ_ARRAY) arrays++;
    else if (obj->type == OBJ_OBJECT) objects++;
    obj = obj->next;
  }
  printf("  objects: %d (strings=%d, arrays=%d, objects=%d)\n\n", obj_count, strings, arrays, objects);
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

static inline void print_debug_pre(const char* source, ASTNode* ast, ASTStats stats, VM* vm, double startup_ms) {
  printf("startup: %.3fms\n\n", startup_ms);
  printf("source:\n%s\n\n", source);
  printf("ast (code_cap=%d, stack_cap=%d):\n", stats.code_size, stats.max_stack);
  
  ast_print(ast, 0);
  print_bytecode(vm);
  print_arena(&vm->arena, "vm");
  print_gc(vm);
}

static inline void print_debug_post(VM* vm, double exec_ms) {
  printf("\n");
  
  print_arena(&vm->arena, "vm");
  print_gc(vm);
  printf("vm execution: %.3fms\n", exec_ms);
}

#endif
