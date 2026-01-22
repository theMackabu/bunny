#ifndef CODEGEN_H
#define CODEGEN_H

#include "ast.h"
#include "vm/ops.h"
#include "utils.h"

static void codegen_expr(VM* vm, ASTNode* node, Function* current_func) {
  static void* dispatch[] = {
    [NODE_NUMBER] = &&expr_number,
    [NODE_STRING] = &&expr_string,
    [NODE_IDENT] = &&expr_ident,
    [NODE_BINARY] = &&expr_binary,
    [NODE_CALL] = &&expr_call,
    [NODE_PROGRAM] = &&done,
    [NODE_FUNC_DEF] = &&done,
    [NODE_RETURN] = &&done,
    [NODE_EXPR_STMT] = &&done
  };

  goto *dispatch[node->type];

  expr_number: {
    emit(vm, OP_CONST, node->as.number);
    goto done;
  }

  expr_string: {
    int idx = vm_add_string(vm, node->as.string);
    emit(vm, OP_STRING, idx);
    goto done;
  }

  expr_ident: {
    emit(vm, OP_LOAD, find_param(current_func, node->as.ident));
    goto done;
  }

  expr_binary: {
    codegen_expr(vm, node->as.binary.left, current_func);
    codegen_expr(vm, node->as.binary.right, current_func);
    if (node->as.binary.op == '+') emit(vm, OP_ADD, 0);
    goto done;
  }

  expr_call: {
    int argc = node->as.call.args.count;
    each(i, &node->as.call.args) codegen_expr(vm, node->as.call.args.items[i], current_func);
    int extern_id = find_cfunc(vm, node->as.call.name);
    if (extern_id != -1) emit(vm, OP_EXTERN, (argc << 16) | extern_id);
    else emit(vm, OP_CALL, find_function(vm, node->as.call.name));
    goto done;
  }

  done:;
}

static void codegen_stmt(VM* vm, ASTNode* node, Function* current_func) {
  static void* dispatch[] = {
    [NODE_RETURN] = &&stmt_return,
    [NODE_EXPR_STMT] = &&stmt_expr,
    [NODE_PROGRAM] = &&stmt_done,
    [NODE_FUNC_DEF] = &&stmt_done,
    [NODE_NUMBER] = &&stmt_done,
    [NODE_STRING] = &&stmt_done,
    [NODE_IDENT] = &&stmt_done,
    [NODE_BINARY] = &&stmt_done,
    [NODE_CALL] = &&stmt_done
  };

  goto *dispatch[node->type];

  stmt_return: {
    codegen_expr(vm, node->as.ret.expr, current_func);
    emit(vm, OP_RETURN, 0);
    goto done;
  }

  stmt_expr: {
    codegen_expr(vm, node->as.expr_stmt, current_func);
    goto done;
  }

  stmt_done:
  done:;
}

static void codegen_func(VM* vm, ASTNode* node) {
  FuncDefNode* def = &node->as.func_def;
  
  if (vm->func_count >= vm->func_cap) {
    int new_cap = vm->func_cap * 2;
    vm->functions = ARENA_GROW(&vm->arena, vm->functions, vm->func_count, new_cap, Function);
    vm->func_cap = new_cap;
  }
  
  char** param_names = ARENA_NEW_N(&vm->arena, char*, def->param_count);
  range(i, def->param_count) param_names[i] = arena_strdup(&vm->arena, def->params[i]);
  
  vm->functions[vm->func_count++] = (Function){
    .name = arena_strdup(&vm->arena, def->name),
    .addr = vm->code_size,
    .params = def->param_count,
    .param_names = param_names
  };
  
  Function* func = &vm->functions[vm->func_count - 1];
  NodeList* body = &def->body->as.program;
  
  each(i, body) codegen_stmt(vm, body->items[i], func);
}

void codegen_program(VM* vm, ASTNode* ast) {
  NodeList* items = &ast->as.program;
  ASTNode* stmts[items->count];
  int stmt_count = 0;
  
  each(i, items) {
    if (items->items[i]->type == NODE_FUNC_DEF) codegen_func(vm, items->items[i]);
    else stmts[stmt_count++] = items->items[i];
  }
  
  vm->entry_point = vm->code_size;
  range(i, stmt_count) codegen_stmt(vm, stmts[i], NULL);
  
  emit(vm, OP_HALT, 0);
}

#endif
