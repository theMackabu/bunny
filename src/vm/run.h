#ifndef VM_RUN_H
#define VM_RUN_H

#include "types.h"
#include "stack.h"
#include "gc.h"

void run_vm(VM* vm) {
  int pc = vm->entry_point;
  int fp = 0;
  
  static void* dispatch[] = {
    &&op_const, &&op_string, &&op_load, &&op_add, &&op_call,
    &&op_return, &&op_extern, &&op_halt
  };
  
  #define DISPATCH() goto *dispatch[vm->code[pc].op]
  #define NEXT() pc++; DISPATCH()
  
  DISPATCH();
  
  op_const: {
    vm_push(vm, bunny_num(vm->code[pc].operand));
    NEXT();
  }
  
  op_string: {
    char* str = vm->strings[vm->code[pc].operand];
    ObjString* obj = gc_string(vm, str, strlen(str));
    vm_push(vm, bunny_obj((Obj*)obj));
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
    Function func = vm->functions[vm->code[pc].operand];
    vm->call_stack[vm->csp++] = pc + 1;
    vm->call_stack[vm->csp++] = fp;
    fp = vm->sp - func.params;
    pc = func.addr;
    DISPATCH();
  }
  
  op_return: {
    bunny_t ret = vm_pop(vm);
    vm->sp = fp;
    fp = vm->call_stack[--vm->csp];
    pc = vm->call_stack[--vm->csp];
    vm_push(vm, ret);
    DISPATCH();
  }
  
  op_extern: {
    cfunc* f = vm->cfuncs[vm->code[pc].operand & 0xFFFF];
    int argc = vm->code[pc].operand >> 16;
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
