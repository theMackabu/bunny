#ifndef VM_RUN_H
#define VM_RUN_H

#include <math.h>
#include "types.h"
#include "stack.h"
#include "gc.h"

#define rt_error(vm, pc, fmt, ...) do { \
  InstrLoc loc = (vm)->code[pc].loc; \
  if (loc.line > 0) \
    vm_error(vm, "[%d:%d] " fmt, loc.line, loc.col, ##__VA_ARGS__); \
  else \
    vm_error(vm, fmt, ##__VA_ARGS__); \
} while(0)

void run_vm(VM* vm) {
  int pc = vm->entry_point;
  int fp = 0;
  int current_func_idx = -1;
  
  static void* dispatch[] = {
    [OP_CONST] = &&op_const,
    [OP_BOOL] = &&op_bool,
    [OP_STR_IMM] = &&op_str_imm,
    [OP_LOADK] = &&op_loadk,
    [OP_LOAD] = &&op_load,
    [OP_STORE] = &&op_store,
    [OP_RESERVE] = &&op_reserve,
    [OP_ADD] = &&op_add,
    [OP_SUB] = &&op_sub,
    [OP_MUL] = &&op_mul,
    [OP_DIV] = &&op_div,
    [OP_MOD] = &&op_mod,
    [OP_EQ] = &&op_eq,
    [OP_LT] = &&op_lt,
    [OP_GT] = &&op_gt,
    [OP_LTEQ] = &&op_lteq,
    [OP_GTEQ] = &&op_gteq,
    [OP_JMP] = &&op_jmp,
    [OP_JMP_FALSE] = &&op_jmp_false,
    [OP_CALL] = &&op_call,
    [OP_RETURN] = &&op_return,
    [OP_EXTERN] = &&op_extern,
    [OP_ARRAY] = &&op_array,
    [OP_INDEX] = &&op_index,
    [OP_INDEX_SET] = &&op_index_set,
    [OP_LENGTH] = &&op_length,
    [OP_OBJECT] = &&op_object,
    [OP_OBJ_GET] = &&op_obj_get,
    [OP_OBJ_SET] = &&op_obj_set,
    [OP_CALL_VALUE] = &&op_call_value,
    [OP_LOAD_GLOBAL] = &&op_load_global,
    [OP_STR_CONCAT] = &&op_str_concat,
    [OP_HALT] = &&op_halt
  };
  
  #define DISPATCH() goto *dispatch[vm->code[pc].op]
  #define NEXT() pc++; DISPATCH()
  
  DISPATCH();
  
  op_const: {
    vm_push(vm, bunny_num((int)vm->code[pc].operand));
    NEXT();
  }
  
  op_bool: {
    vm_push(vm, bunny_bool((int)vm->code[pc].operand));
    NEXT();
  }
  
  op_str_imm: {
    uint64_t packed = (uint64_t)vm->code[pc].operand;
    size_t len = packed & 0xFF;
    char buf[8];
    for (size_t i = 0; i < len; i++) {
      buf[i] = (packed >> (8 + i * 8)) & 0xFF;
    }
    buf[len] = '\0';
    ObjString* obj = gc_string(vm, buf, len);
    vm_push(vm, bunny_str(obj));
    NEXT();
  }
  
  op_loadk: {
    if (current_func_idx >= 0) {
      Function* func = &vm->functions[current_func_idx];
      int idx = (int)vm->code[pc].operand;
      char* str = (char*)(uintptr_t)vdata(func->constants[idx]);
      ObjString* obj = gc_string(vm, str, strlen(str));
      vm_push(vm, bunny_str(obj));
    } else {
      char* str = (char*)(intptr_t)vm->code[pc].operand;
      ObjString* obj = gc_string(vm, str, strlen(str));
      vm_push(vm, bunny_str(obj));
    }
    NEXT();
  }
  
  op_load: {
    vm_push(vm, vm->stack[fp + vm->code[pc].operand]);
    NEXT();
  }
  
  op_store: {
    bunny_t val = vm_pop(vm);
    vm->stack[fp + vm->code[pc].operand] = val;
    NEXT();
  }
  
  op_reserve: {
    int slots = (int)vm->code[pc].operand;
    for (int i = 0; i < slots; i++) {
      vm_push(vm, bunny_nil());
    }
    NEXT();
  }
  
  op_add: {
    bunny_t b = vm_pop(vm);
    bunny_t a = vm_pop(vm);
    vm_push(vm, bunny_num(bunny_as_num(a) + bunny_as_num(b)));
    NEXT();
  }
  
  op_sub: {
    bunny_t b = vm_pop(vm);
    bunny_t a = vm_pop(vm);
    vm_push(vm, bunny_num(bunny_as_num(a) - bunny_as_num(b)));
    NEXT();
  }
  
  op_mul: {
    bunny_t b = vm_pop(vm);
    bunny_t a = vm_pop(vm);
    vm_push(vm, bunny_num(bunny_as_num(a) * bunny_as_num(b)));
    NEXT();
  }
  
  op_div: {
    bunny_t b = vm_pop(vm);
    bunny_t a = vm_pop(vm);
    double divisor = bunny_as_num(b);
    if (divisor == 0) {
      rt_error(vm, pc, "division by zero");
      goto op_halt;
    }
    vm_push(vm, bunny_num(bunny_as_num(a) / divisor));
    NEXT();
  }
  
  op_mod: {
    bunny_t b = vm_pop(vm);
    bunny_t a = vm_pop(vm);
    double divisor = bunny_as_num(b);
    if (divisor == 0) {
      rt_error(vm, pc, "modulo by zero");
      goto op_halt;
    }
    vm_push(vm, bunny_num(fmod(bunny_as_num(a), divisor)));
    NEXT();
  }
  
  op_eq: {
    bunny_t b = vm_pop(vm);
    bunny_t a = vm_pop(vm);
    vm_push(vm, bunny_bool(bunny_as_num(a) == bunny_as_num(b)));
    NEXT();
  }
  
  op_lt: {
    bunny_t b = vm_pop(vm);
    bunny_t a = vm_pop(vm);
    vm_push(vm, bunny_bool(bunny_as_num(a) < bunny_as_num(b)));
    NEXT();
  }
  
  op_gt: {
    bunny_t b = vm_pop(vm);
    bunny_t a = vm_pop(vm);
    vm_push(vm, bunny_bool(bunny_as_num(a) > bunny_as_num(b)));
    NEXT();
  }
  
  op_lteq: {
    bunny_t b = vm_pop(vm);
    bunny_t a = vm_pop(vm);
    vm_push(vm, bunny_bool(bunny_as_num(a) <= bunny_as_num(b)));
    NEXT();
  }
  
  op_gteq: {
    bunny_t b = vm_pop(vm);
    bunny_t a = vm_pop(vm);
    vm_push(vm, bunny_bool(bunny_as_num(a) >= bunny_as_num(b)));
    NEXT();
  }
  
  op_jmp: {
    pc = (int)vm->code[pc].operand;
    DISPATCH();
  }
  
  op_jmp_false: {
    bunny_t cond = vm_pop(vm);
    int is_false = bunny_is_nil(cond) ||
      (bunny_is_bool(cond) && !bunny_as_bool(cond)) ||
      (bunny_is_num(cond) && bunny_as_num(cond) == 0);
    
    if (is_false) {
      pc = (int)vm->code[pc].operand;
      DISPATCH();
    }
    NEXT();
  }
  
  op_call: {
    int func_idx = (int)vm->code[pc].operand;
    Function func = vm->functions[func_idx];
    vm->call_stack[vm->csp++] = pc + 1;
    vm->call_stack[vm->csp++] = fp;
    vm->call_stack[vm->csp++] = current_func_idx;
    current_func_idx = func_idx;
    fp = vm->sp - func.params;
    pc = func.addr;
    DISPATCH();
  }
  
  op_return: {
    bunny_t ret = vm_pop(vm);
    vm->sp = fp;
    current_func_idx = vm->call_stack[--vm->csp];
    fp = vm->call_stack[--vm->csp];
    pc = vm->call_stack[--vm->csp];
    vm_push(vm, ret);
    DISPATCH();
  }
  
  op_extern: {
    cfunc* f = vm->cfuncs[vm->code[pc].operand & 0xFFFF];
    int argc = (int)(vm->code[pc].operand >> 16);
    bunny_t* args = new bunny_t[argc];
    for (int i = argc - 1; i >= 0; i--) args[i] = vm_pop(vm);
    vm_push(vm, f->call(vm, args, argc));
    delete[] args;
    if (vm->error) goto op_halt;
    NEXT();
  }
  
  op_array: {
    int count = (int)vm->code[pc].operand;
    ObjArray* arr = gc_array(vm, count);
    for (int i = count - 1; i >= 0; i--) {
      arr->items[i] = vm_pop(vm);
    }
    arr->count = count;
    vm_push(vm, bunny_arr(arr));
    NEXT();
  }
  
  op_index: {
    bunny_t idx_val = vm_pop(vm);
    bunny_t arr_val = vm_pop(vm);
    
    if (!bunny_is_arr(arr_val)) {
      rt_error(vm, pc, "cannot index non-array");
      goto op_halt;
    }
    
    ObjArray* arr = bunny_as_arr(arr_val);
    int idx = bunny_as_int(idx_val);
    
    if (idx < 0 || idx >= arr->count) {
      vm_push(vm, bunny_nil());
    } else {
      vm_push(vm, arr->items[idx]);
    }
    NEXT();
  }
  
  op_index_set: {
    bunny_t val = vm_pop(vm);
    bunny_t idx_val = vm_pop(vm);
    bunny_t arr_val = vm_pop(vm);
    
    if (!bunny_is_arr(arr_val)) {
      rt_error(vm, pc, "cannot index non-array");
      goto op_halt;
    }
    
    ObjArray* arr = bunny_as_arr(arr_val);
    int idx = bunny_as_int(idx_val);
    
    if (idx < 0) {
      rt_error(vm, pc, "negative array index");
      goto op_halt;
    }
    
    while (idx >= arr->cap) {
      arr->cap = arr->cap ? arr->cap * 2 : 8;
      arr->items = (bunny_t*)realloc(arr->items, sizeof(bunny_t) * arr->cap);
    }
    
    while (arr->count <= idx) {
      arr->items[arr->count++] = bunny_nil();
    }
    
    arr->items[idx] = val;
    NEXT();
  }
  
  op_length: {
    bunny_t val = vm_pop(vm);
    uint8_t t = vtype(val);
    
    if (t == T_ARR) {
      ObjArray* arr = bunny_as_arr(val);
      vm_push(vm, bunny_num(arr ? arr->count : 0));
    } else if (t == T_STR) {
      ObjString* str = bunny_as_str(val);
      vm_push(vm, bunny_num(str ? (double)str->len : 0));
    } else if (t == T_OBJ) {
      ObjObject* obj = bunny_as_object(val);
      vm_push(vm, bunny_num(obj ? obj->count : 0));
    } else {
      vm_push(vm, bunny_num(0));
    }
    NEXT();
  }
  
  op_object: {
    int cap = (int)vm->code[pc].operand;
    ObjObject* obj = gc_object(vm, cap > 0 ? cap * 2 : 8);
    vm_push(vm, bunny_obj((Obj*)obj));
    NEXT();
  }
  
  op_obj_get: {
    bunny_t key = vm_pop(vm);
    bunny_t obj_val = vm_pop(vm);
    
    ObjObject* obj = bunny_as_object(obj_val);
    if (!obj) {
      rt_error(vm, pc, "cannot get property of non-object");
      goto op_halt;
    }
    
    vm_push(vm, obj_get(obj, key));
    NEXT();
  }
  
  op_obj_set: {
    bunny_t val = vm_pop(vm);
    bunny_t key = vm_pop(vm);
    bunny_t obj_val = vm->stack[vm->sp - 1];
    
    ObjObject* obj = bunny_as_object(obj_val);
    if (!obj) {
      rt_error(vm, pc, "cannot set property on non-object");
      goto op_halt;
    }
    
    obj_set(obj, key, val);
    NEXT();
  }
  
  op_call_value: {
    int argc = (int)vm->code[pc].operand;
    bunny_t fn_val = vm->stack[vm->sp - argc - 1];
    
    ObjCFunc* fn = bunny_as_cfunc(fn_val);
    if (!fn) {
      rt_error(vm, pc, "cannot call non-function value");
      goto op_halt;
    }
    
    bunny_t* args = new bunny_t[argc];
    for (int i = argc - 1; i >= 0; i--) args[i] = vm_pop(vm);
    vm_pop(vm);
    
    vm_push(vm, fn->call(vm, args, argc));
    delete[] args;
    if (vm->error) goto op_halt;
    NEXT();
  }
  
  op_load_global: {
    int idx = (int)vm->code[pc].operand;
    if (idx < 0 || idx >= vm->globals.count) {
      rt_error(vm, pc, "invalid global index");
      goto op_halt;
    }
    vm_push(vm, vm->globals.values[idx]);
    NEXT();
  }
  
  op_str_concat: {
    int count = (int)vm->code[pc].operand;
    if (count == 0) {
      ObjString* empty = gc_string(vm, "", 0);
      vm_push(vm, bunny_str(empty));
      NEXT();
    }
    
    size_t total_len = 0;
    for (int i = 0; i < count; i++) {
      bunny_t val = vm->stack[vm->sp - count + i];
      ObjString* s = bunny_as_str(val);
      if (s) total_len += s->len; else {
        char* str = bunny_to_string(&vm->arena, val);
        vm->stack[vm->sp - count + i] = bunny_str(gc_string(vm, str, strlen(str)));
        total_len += bunny_as_str(vm->stack[vm->sp - count + i])->len;
      }
    }
    
    char* result = ARENA_NEW_N(&vm->arena, char, total_len + 1);
    char* ptr = result;
    
    for (int i = 0; i < count; i++) {
      ObjString* s = bunny_as_str(vm->stack[vm->sp - count + i]);
      memcpy(ptr, s->data, s->len);
      ptr += s->len;
    }
    
    *ptr = '\0';
    vm->sp -= count;
    
    ObjString* obj = gc_string_raw(vm, result, total_len);
    vm_push(vm, bunny_str(obj));
    NEXT();
  }
  
  op_halt: return;
  
  #undef DISPATCH
  #undef NEXT
}

#endif
