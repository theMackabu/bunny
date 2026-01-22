#ifndef CODEGEN_H
#define CODEGEN_H

#include "ast.h"
#include "../vm/ops.h"
#include "utils.h"

#define STR_IMM_MAX 7

static int func_add_const(VM* vm, Function* func, bunny_t val) {
  if (!func) return -1;
  if (func->const_count >= func->const_cap) {
    int new_cap = func->const_cap ? func->const_cap * 2 : 4;
    func->constants = ARENA_GROW(&vm->arena, func->constants, func->const_count, new_cap, bunny_t);
    func->const_cap = new_cap;
  }
  func->constants[func->const_count] = val;
  return func->const_count++;
}

static int func_add_string(VM* vm, Function* func, const char* str) {
  bunny_t val = {.type = VAL_INT, .as.i = 0};
  int idx = func_add_const(vm, func, val);
  func->constants[idx].as.obj = (Obj*)(intptr_t)arena_strdup(&vm->arena, str);
  return idx;
}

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
    char* str = node->as.string;
    size_t len = strlen(str);
    
    if (len <= STR_IMM_MAX) {
      uint64_t packed = len;
      for (size_t i = 0; i < len; i++) {
        packed |= ((uint64_t)(uint8_t)str[i]) << (8 + i * 8);
      }
      emit(vm, OP_STR_IMM, (int64_t)packed);
    } else if (current_func) {
      int idx = func_add_string(vm, current_func, str);
      emit(vm, OP_LOADK, idx);
    } else {
      emit(vm, OP_LOADK, (int64_t)(intptr_t)arena_strdup(&vm->arena, str));
    }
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
    .param_names = param_names,
    .constants = NULL,
    .const_count = 0,
    .const_cap = 0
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
