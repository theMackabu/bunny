#ifndef CODEGEN_H
#define CODEGEN_H

#include "vm/ops.h"
#include "modules/ast.h"
#include "modules/lexer.h"
#include "modules/utils.h"

#define vm_error_at(vm, loc, fmt, ...) \
  vm_error(vm, "[%d:%d] " fmt, (loc).line, (loc).col, ##__VA_ARGS__)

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
  bunny_t val = bunny_num(0);
  int idx = func_add_const(vm, func, val);
  func->constants[idx] = mkval(T_OBJ, (uint64_t)(uintptr_t)arena_strdup(&vm->arena, str));
  return idx;
}

typedef struct {
  char** names;
  uint32_t* flags;
  int count;
  int cap;
} Locals;

static int find_local(Locals* locals, const char* name) {
  if (!locals) return -1;
  for (int i = 0; i < locals->count; i++) {
    if (strcmp(locals->names[i], name) == 0) return i;
  }
  return -1;
}

static int is_local_const(Locals* locals, int slot) {
  if (!locals || slot < 0 || slot >= locals->count) return 0;
  return (locals->flags[slot] & CONSTMASK) != 0;
}

static int add_local(VM* vm, Locals* locals, const char* name, int is_const) {
  if (locals->count >= locals->cap) {
    int new_cap = locals->cap ? locals->cap * 2 : 8;
    locals->names = ARENA_GROW(&vm->arena, locals->names, locals->count, new_cap, char*);
    locals->flags = ARENA_GROW(&vm->arena, locals->flags, locals->count, new_cap, uint32_t);
    locals->cap = new_cap;
  }
  locals->names[locals->count] = arena_strdup(&vm->arena, name);
  locals->flags[locals->count] = is_const ? CONSTMASK : 0;
  return locals->count++;
}

static void codegen_expr(VM* vm, ASTNode* node, Function* current_func, Locals* locals);

static void codegen_expr(VM* vm, ASTNode* node, Function* current_func, Locals* locals) {
  if (!node) return;
  emit_set_loc(node->loc.line, node->loc.col);
  
  static void* dispatch[] = {
    [NODE_NUMBER] = &&expr_number,
    [NODE_STRING] = &&expr_string,
    [NODE_BOOL] = &&expr_bool,
    [NODE_IDENT] = &&expr_ident,
    [NODE_BINARY] = &&expr_binary,
    [NODE_CALL] = &&expr_call,
    [NODE_ARRAY] = &&expr_array,
    [NODE_INDEX] = &&expr_index,
    [NODE_PROPERTY] = &&expr_property,
    [NODE_OBJECT] = &&expr_object,
    [NODE_METHOD_CALL] = &&expr_method_call,
    [NODE_TEMPLATE_STRING] = &&expr_template,
    [NODE_PROGRAM] = &&done,
    [NODE_FUNC_DEF] = &&done,
    [NODE_RETURN] = &&done,
    [NODE_EXPR_STMT] = &&done,
    [NODE_IF] = &&done,
    [NODE_WHILE] = &&done,
    [NODE_VAR_DECL] = &&done,
    [NODE_ASSIGN] = &&done,
    [NODE_INDEX_ASSIGN] = &&done,
  };

  goto *dispatch[node->type];
  
  expr_template: {
    int count = node->as.template_string.parts.count;
    each(i, &node->as.template_string.parts) {
      codegen_expr(vm, node->as.template_string.parts.items[i], current_func, locals);
    }
    emit(vm, OP_STR_CONCAT, count);
    goto done;
  }

  expr_number: {
    emit(vm, OP_CONST, node->as.number);
    goto done;
  }

  expr_bool: {
    emit(vm, OP_BOOL, node->as.boolean);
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
    int local = find_local(locals, node->as.ident);
    if (local >= 0) {
      int param_offset = current_func ? current_func->params : 0;
      emit(vm, OP_LOAD, param_offset + local);
    } else {
      int param = find_param(current_func, node->as.ident);
      if (param >= 0) {
        emit(vm, OP_LOAD, param);
      } else {
        int global = find_global(vm, node->as.ident);
        if (global >= 0) {
          emit(vm, OP_LOAD_GLOBAL, global);
        } else {
          vm_error_at(vm, node->loc, "undefined variable '%s'", node->as.ident);
          goto done;
        }
      }
    }
    goto done;
  }

  expr_binary: {
    codegen_expr(vm, node->as.binary.left, current_func, locals);
    codegen_expr(vm, node->as.binary.right, current_func, locals);
    switch (node->as.binary.op) {
      case '+': emit(vm, OP_ADD, 0); break;
      case '-': emit(vm, OP_SUB, 0); break;
      case '*': emit(vm, OP_MUL, 0); break;
      case '/': emit(vm, OP_DIV, 0); break;
      case '%': emit(vm, OP_MOD, 0); break;
      case '=': emit(vm, OP_EQ, 0); break;
      case '<': emit(vm, OP_LT, 0); break;
      case '>': emit(vm, OP_GT, 0); break;
      case 'l': emit(vm, OP_LTEQ, 0); break;
      case 'g': emit(vm, OP_GTEQ, 0); break;
    }
    goto done;
  }

  expr_call: {
    int argc = node->as.call.args.count;
    each(i, &node->as.call.args) codegen_expr(vm, node->as.call.args.items[i], current_func, locals);
    int extern_id = find_cfunc(vm, node->as.call.name);
    if (extern_id != -1) {
      emit(vm, OP_EXTERN, (argc << 16) | extern_id);
    } else {
      int func_id = find_function(vm, node->as.call.name);
      if (func_id == -1) {
        vm_error_at(vm, node->loc, "unknown function '%s'", node->as.call.name);
      }
      emit(vm, OP_CALL, func_id);
    }
    goto done;
  }
  
  expr_array: {
    int count = node->as.array.items.count;
    each(i, &node->as.array.items) {
      codegen_expr(vm, node->as.array.items.items[i], current_func, locals);
    }
    emit(vm, OP_ARRAY, count);
    goto done;
  }
  
  expr_index: {
    codegen_expr(vm, node->as.index.object, current_func, locals);
    codegen_expr(vm, node->as.index.index, current_func, locals);
    emit(vm, OP_INDEX, 0);
    goto done;
  }
  
  expr_property: {
    codegen_expr(vm, node->as.property.object, current_func, locals);
    
    PropID pid = prop_id(node->as.property.name);
    if (pid == PROP_LENGTH) {
      emit(vm, OP_LENGTH, 0);
    } else {
      char* name = node->as.property.name;
      size_t len = strlen(name);
      if (len <= STR_IMM_MAX) {
        uint64_t packed = len;
        for (size_t i = 0; i < len; i++) {
          packed |= ((uint64_t)(uint8_t)name[i]) << (8 + i * 8);
        }
        emit(vm, OP_STR_IMM, (int64_t)packed);
      } else if (current_func) {
        int idx = func_add_string(vm, current_func, name);
        emit(vm, OP_LOADK, idx);
      } else emit(vm, OP_LOADK, (int64_t)(intptr_t)arena_strdup(&vm->arena, name));
      emit(vm, OP_OBJ_GET, 0);
    }
    goto done;
  }
  
  expr_object: {
    int count = node->as.object.keys.count;
    emit(vm, OP_OBJECT, count);
    each(i, &node->as.object.keys) {
      codegen_expr(vm, node->as.object.keys.items[i], current_func, locals);
      codegen_expr(vm, node->as.object.values.items[i], current_func, locals);
      emit(vm, OP_OBJ_SET, 0);
    }
    goto done;
  }
  
  expr_method_call: {
    codegen_expr(vm, node->as.method_call.object, current_func, locals);
    int argc = node->as.method_call.args.count;
    each(i, &node->as.method_call.args) {
      codegen_expr(vm, node->as.method_call.args.items[i], current_func, locals);
    }
    emit(vm, OP_CALL_VALUE, argc);
    goto done;
  }

  done:;
}

static void codegen_stmt(VM* vm, ASTNode* node, Function* current_func, Locals* locals);
static void codegen_block(VM* vm, ASTNode* block, Function* current_func, Locals* locals);

static void codegen_block(VM* vm, ASTNode* block, Function* current_func, Locals* locals) {
  if (!block) return;
  NodeList* stmts = &block->as.program;
  each(i, stmts) codegen_stmt(vm, stmts->items[i], current_func, locals);
}

static void codegen_stmt(VM* vm, ASTNode* node, Function* current_func, Locals* locals) {
  if (!node) return;
  emit_set_loc(node->loc.line, node->loc.col);
  
  static void* dispatch[] = {
    [NODE_RETURN] = &&stmt_return,
    [NODE_EXPR_STMT] = &&stmt_expr,
    [NODE_IF] = &&stmt_if,
    [NODE_WHILE] = &&stmt_while,
    [NODE_VAR_DECL] = &&stmt_var_decl,
    [NODE_ASSIGN] = &&stmt_assign,
    [NODE_COMPOUND_ASSIGN] = &&stmt_compound_assign,
    [NODE_INCDEC] = &&stmt_incdec,
    [NODE_INDEX_ASSIGN] = &&stmt_index_assign,
    [NODE_PROPERTY_ASSIGN] = &&stmt_prop_assign,
    [NODE_PROGRAM] = &&stmt_done,
    [NODE_FUNC_DEF] = &&stmt_done,
    [NODE_NUMBER] = &&stmt_done,
    [NODE_STRING] = &&stmt_done,
    [NODE_BOOL] = &&stmt_done,
    [NODE_IDENT] = &&stmt_done,
    [NODE_BINARY] = &&stmt_done,
    [NODE_CALL] = &&stmt_done,
    [NODE_ARRAY] = &&stmt_done,
    [NODE_INDEX] = &&stmt_done,
    [NODE_PROPERTY] = &&stmt_done,
    [NODE_OBJECT] = &&stmt_done,
    [NODE_METHOD_CALL] = &&stmt_done
  };

  goto *dispatch[node->type];

  stmt_return: {
    if (!current_func) {
      vm_error_at(vm, node->loc, "'return' outside of function");
      goto done;
    }
    codegen_expr(vm, node->as.ret.expr, current_func, locals);
    emit(vm, OP_RETURN, 0);
    goto done;
  }

  stmt_expr: {
    codegen_expr(vm, node->as.expr_stmt, current_func, locals);
    goto done;
  }
  
  stmt_if: {
    codegen_expr(vm, node->as.if_stmt.cond, current_func, locals);
    int jmp_false_addr = vm->code_size;
    emit(vm, OP_JMP_FALSE, 0);
    
    codegen_block(vm, node->as.if_stmt.then_block, current_func, locals);
    
    if (node->as.if_stmt.else_block) {
      int jmp_end_addr = vm->code_size;
      emit(vm, OP_JMP, 0);
      vm->code[jmp_false_addr].operand = vm->code_size;
      codegen_block(vm, node->as.if_stmt.else_block, current_func, locals);
      vm->code[jmp_end_addr].operand = vm->code_size;
    } else {
      vm->code[jmp_false_addr].operand = vm->code_size;
    }
    goto done;
  }
  
  stmt_while: {
    int loop_start = vm->code_size;
    codegen_expr(vm, node->as.while_stmt.cond, current_func, locals);
    int jmp_false_addr = vm->code_size;
    emit(vm, OP_JMP_FALSE, 0);
    
    codegen_block(vm, node->as.while_stmt.body, current_func, locals);
    emit(vm, OP_JMP, loop_start);
    vm->code[jmp_false_addr].operand = vm->code_size;
    goto done;
  }
  
  stmt_var_decl: {
    int slot = add_local(vm, locals, node->as.var_decl.name, node->as.var_decl.is_const);
    if (node->as.var_decl.init) {
      codegen_expr(vm, node->as.var_decl.init, current_func, locals);
    } else {
      emit(vm, OP_CONST, 0);
    }
    int param_offset = current_func ? current_func->params : 0;
    emit(vm, OP_STORE, param_offset + slot);
    goto done;
  }
  
  stmt_assign: {
    int local = find_local(locals, node->as.assign.name);
    if (local >= 0 && is_local_const(locals, local)) {
      vm_error_at(vm, node->loc, "cannot reassign const variable '%s'", node->as.assign.name);
      goto done;
    }
    codegen_expr(vm, node->as.assign.value, current_func, locals);
    if (local >= 0) {
      int param_offset = current_func ? current_func->params : 0;
      emit(vm, OP_STORE, param_offset + local);
    }
    goto done;
  }
  
  stmt_compound_assign: {
    char* name = node->as.compound_assign.name;
    int local = find_local(locals, name);
    if (local >= 0 && is_local_const(locals, local)) {
      vm_error_at(vm, node->loc, "cannot reassign const variable '%s'", name);
      goto done;
    }
    
    int param_offset = current_func ? current_func->params : 0;
    int slot = -1;
    
    if (local >= 0) {
      slot = param_offset + local;
    } else {
      int param = find_param(current_func, name);
      if (param < 0) {
        vm_error_at(vm, node->loc, "undefined variable '%s'", name);
        goto done;
      }
      slot = param;
    }
    
    emit(vm, OP_LOAD, slot);
    codegen_expr(vm, node->as.compound_assign.value, current_func, locals);
    
    switch (node->as.compound_assign.op) {
      case '+': emit(vm, OP_ADD, 0); break;
      case '-': emit(vm, OP_SUB, 0); break;
      case '*': emit(vm, OP_MUL, 0); break;
      case '/': emit(vm, OP_DIV, 0); break;
    }
    
    emit(vm, OP_STORE, slot);
    goto done;
  }
  
  stmt_incdec: {
    char* name = node->as.incdec.name;
    int local = find_local(locals, name);
    if (local >= 0 && is_local_const(locals, local)) {
      vm_error_at(vm, node->loc, "cannot reassign const variable '%s'", name);
      goto done;
    }
    
    int param_offset = current_func ? current_func->params : 0;
    int slot = -1;
    
    if (local >= 0) {
      slot = param_offset + local;
    } else {
      int param = find_param(current_func, name);
      if (param < 0) {
        vm_error_at(vm, node->loc, "undefined variable '%s'", name);
        goto done;
      }
      slot = param;
    }
    
    emit(vm, OP_LOAD, slot);
    emit(vm, OP_CONST, 1);
    emit(vm, node->as.incdec.op == '+' ? OP_ADD : OP_SUB, 0);
    emit(vm, OP_STORE, slot);
    goto done;
  }
  
  stmt_index_assign: {
    codegen_expr(vm, node->as.index_assign.object, current_func, locals);
    codegen_expr(vm, node->as.index_assign.index, current_func, locals);
    codegen_expr(vm, node->as.index_assign.value, current_func, locals);
    emit(vm, OP_INDEX_SET, 0);
    goto done;
  }
  
  stmt_prop_assign: {
    codegen_expr(vm, node->as.prop_assign.object, current_func, locals);
    
    char* name = node->as.prop_assign.name;
    size_t len = strlen(name);
    if (len <= STR_IMM_MAX) {
      uint64_t packed = len;
      for (size_t i = 0; i < len; i++) {
        packed |= ((uint64_t)(uint8_t)name[i]) << (8 + i * 8);
      }
      emit(vm, OP_STR_IMM, (int64_t)packed);
    } else if (current_func) {
      int idx = func_add_string(vm, current_func, name);
      emit(vm, OP_LOADK, idx);
    } else emit(vm, OP_LOADK, (int64_t)(intptr_t)arena_strdup(&vm->arena, name));
    
    codegen_expr(vm, node->as.prop_assign.value, current_func, locals);
    emit(vm, OP_OBJ_SET, 0);
    goto done;
  }

  stmt_done:
  done:;
}

static void codegen_func(VM* vm, ASTNode* node) {
  FuncDefNode* def = &node->as.func_def;
  
  if (vm->func_count >= vm->func_cap) {
    int new_cap = vm->func_cap ? vm->func_cap * 2 : 4;
    vm->functions = ARENA_GROW(&vm->arena, vm->functions, vm->func_count, new_cap, Function);
    vm->func_cap = new_cap;
  }
  
  char** param_names = ARENA_NEW_N(&vm->arena, char*, def->param_count);
  range(i, def->param_count) param_names[i] = arena_strdup(&vm->arena, def->params[i]);
  
  int reserve_addr = vm->code_size;
  emit(vm, OP_RESERVE, 0);
  
  vm->functions[vm->func_count++] = (Function){
    .name = arena_strdup(&vm->arena, def->name),
    .addr = reserve_addr,
    .params = def->param_count,
    .param_names = param_names,
    .constants = NULL,
    .const_count = 0,
    .const_cap = 0
  };
  
  Function* func = &vm->functions[vm->func_count - 1];
  NodeList* body = &def->body->as.program;
  
  Locals locals = {0};
  each(i, body) codegen_stmt(vm, body->items[i], func, &locals);
  
  vm->code[reserve_addr].operand = locals.count;
}

void codegen_program(VM* vm, ASTNode* ast) {
  NodeList* items = &ast->as.program;
  ASTNode** stmts = new ASTNode*[items->count];
  int stmt_count = 0;
  
  each(i, items) {
    if (items->items[i]->type == NODE_FUNC_DEF) codegen_func(vm, items->items[i]);
    else stmts[stmt_count++] = items->items[i];
  }
  
  vm->entry_point = vm->code_size;
  int reserve_addr = vm->code_size;
  emit(vm, OP_RESERVE, 0);
  
  Locals locals = {0};
  range(i, stmt_count) codegen_stmt(vm, stmts[i], NULL, &locals);
  
  delete[] stmts;
  vm->code[reserve_addr].operand = locals.count;
  emit(vm, OP_HALT, 0);
}

#endif
