#ifndef VM_RUN_H
#define VM_RUN_H

#include "types.h"
#include "stack.h"

void run_vm(VM* vm) {
  int pc = vm->entry_point;
  int fp = 0;
  
  static void* dispatch[] = {
    &&op_const, &&op_load, &&op_add, &&op_call,
    &&op_return, &&op_extern, &&op_halt
  };
  
  #define DISPATCH() goto *dispatch[vm->code[pc].op]
  #define NEXT() pc++; DISPATCH()
  
  DISPATCH();
  
  op_const: {
    vm_push(vm, (Value){vm->code[pc].operand});
    NEXT();
  }
  
  op_load: {
    vm_push(vm, vm->stack[fp + vm->code[pc].operand]);
    NEXT();
  }
  
  op_add: {
    Value b = vm_pop(vm);
    Value a = vm_pop(vm);
    vm_push(vm, (Value){a.value + b.value});
    NEXT();
  }
  
  op_call: {
    Function func = vm->functions[vm->code[pc].operand];
    vm->call_stack[vm->csp++] = pc + 1;
    vm->call_stack[vm->csp++] = fp;
    fp = vm->sp - func.params;
    pc = func.addr;
    DISPATCH();
  }
  
  op_return: {
    Value ret = vm_pop(vm);
    vm->sp = fp;
    fp = vm->call_stack[--vm->csp];
    pc = vm->call_stack[--vm->csp];
    vm_push(vm, ret);
    DISPATCH();
  }
  
  op_extern: {
    vm->externs[vm->code[pc].operand].fn(vm);
    NEXT();
  }
  
  op_halt: return;
  
  #undef DISPATCH
  #undef NEXT
}

#endif
