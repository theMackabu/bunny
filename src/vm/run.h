#ifndef VM_RUN_H
#define VM_RUN_H

#include "types.h"
#include "stack.h"
#include "gc.h"

void run_vm(VM* vm) {
  int pc = vm->entry_point;
  int fp = 0;
  int current_func_idx = -1;
  
  static void* dispatch[] = {
    &&op_const, &&op_str_imm, &&op_loadk, &&op_load,
    &&op_add, &&op_call, &&op_return, &&op_extern, &&op_halt
  };
  
  #define DISPATCH() goto *dispatch[vm->code[pc].op]
  #define NEXT() pc++; DISPATCH()
  
  DISPATCH();
  
  op_const: {
    vm_push(vm, bunny_num((int)vm->code[pc].operand));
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
    vm_push(vm, bunny_obj((Obj*)obj));
    NEXT();
  }
  
  op_loadk: {
    if (current_func_idx >= 0) {
      Function* func = &vm->functions[current_func_idx];
      int idx = (int)vm->code[pc].operand;
      char* str = (char*)(intptr_t)func->constants[idx].as.obj;
      ObjString* obj = gc_string(vm, str, strlen(str));
      vm_push(vm, bunny_obj((Obj*)obj));
    } else {
      char* str = (char*)(intptr_t)vm->code[pc].operand;
      ObjString* obj = gc_string(vm, str, strlen(str));
      vm_push(vm, bunny_obj((Obj*)obj));
    }
    NEXT();
  }
  
  op_load: {
    vm_push(vm, vm->stack[fp + vm->code[pc].operand]);
    NEXT();
  }
  
  op_add: {
    bunny_t b = vm_pop(vm);
    bunny_t a = vm_pop(vm);
    vm_push(vm, bunny_num(bunny_as_int(a) + bunny_as_int(b)));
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
    bunny_t args[argc];
    for (int i = argc - 1; i >= 0; i--) args[i] = vm_pop(vm);
    vm_push(vm, f->call(vm, args, argc));
    if (vm->error) goto op_halt;
    NEXT();
  }
  
  op_halt: return;
  
  #undef DISPATCH
  #undef NEXT
}

#endif
