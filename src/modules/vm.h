#ifndef VM_H
#define VM_H

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

typedef enum {
  OP_CONST,
  OP_LOAD,
  OP_ADD,
  OP_CALL,
  OP_RETURN,
  OP_EXTERN,
  OP_HALT
} Opcode;

typedef struct {
  int value;
} Value;

typedef struct {
  Opcode op;
  int operand;
} Instruction;

typedef struct {
  char* name;
  int addr;
  int params;
  char** param_names;
} Function;

typedef struct VM VM;
typedef void (*ExternFn)(VM* vm);

typedef struct {
  char* name;
  ExternFn fn;
  int params;
} ExternFunc;

struct VM {
  Instruction* code;
  int code_size;
  int entry_point;
  Value* stack;
  int sp;
  int* call_stack;
  int csp;
  Function* functions;
  int func_count;
  ExternFunc* externs;
  int extern_count;
};

static void vm_push(VM* vm, Value v) { vm->stack[vm->sp++] = v; }
static Value vm_pop(VM* vm) { return vm->stack[--vm->sp]; }

static void extern_println(VM* vm) {
  Value v = vm_pop(vm);
  printf("%d\n", v.value);
  Value ret = {0};
  vm_push(vm, ret);
}

static void extern_bunny(VM* vm) {
  printf("squeak\n");
  Value ret = {0};
  vm_push(vm, ret);
}

static VM* vm_create(int code_cap, int stack_cap) {
  VM* vm = malloc(sizeof(VM));
  vm->code = malloc(sizeof(Instruction) * code_cap);
  vm->code_size = 0;
  vm->entry_point = 0;
  vm->stack = malloc(sizeof(Value) * stack_cap);
  vm->sp = 0;
  vm->call_stack = malloc(sizeof(int) * 64);
  vm->csp = 0;
  vm->functions = malloc(sizeof(Function) * 16);
  vm->func_count = 0;
  vm->externs = malloc(sizeof(ExternFunc) * 16);
  vm->extern_count = 0;
  
  vm->externs[vm->extern_count++] = (ExternFunc){"std.io.println", extern_println, 1};
  vm->externs[vm->extern_count++] = (ExternFunc){"bunny.squeak", extern_bunny, 0};
  
  return vm;
}

static void emit(VM* vm, Opcode op, int operand) {
  vm->code[vm->code_size].op = op;
  vm->code[vm->code_size].operand = operand;
  vm->code_size++;
}

static int find_param(Function* func, const char* name) {
  for (int i = 0; i < func->params; i++) {
    if (strcmp(func->param_names[i], name) == 0) return func->params - 1 - i;
  }
  return -1;
}

static int find_function(VM* vm, const char* name) {
  for (int i = 0; i < vm->func_count; i++) {
    if (strcmp(vm->functions[i].name, name) == 0) return i;
  }
  return -1;
}

static int find_extern(VM* vm, const char* name) {
  for (int i = 0; i < vm->extern_count; i++) {
    if (strcmp(vm->externs[i].name, name) == 0) return i;
  }
  return -1;
}

static void run_vm(VM* vm) {
  int pc = vm->entry_point;
  int fp = 0;
  
  static void* dispatch_table[] = {
    &&op_const, &&op_load, &&op_add, &&op_call,
    &&op_return, &&op_extern, &&op_halt
  };
  
  #define DISPATCH() goto *dispatch_table[vm->code[pc].op]
  #define NEXT() pc++; DISPATCH()
  
  DISPATCH();
  
  op_const: {
    Value v = {vm->code[pc].operand};
    vm_push(vm, v);
    NEXT();
  }
  
  op_load: {
    Value v = vm->stack[fp + vm->code[pc].operand];
    vm_push(vm, v);
    NEXT();
  }
  
  op_add: {
    Value b = vm_pop(vm);
    Value a = vm_pop(vm);
    Value result = {a.value + b.value};
    vm_push(vm, result);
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
    ExternFunc ext = vm->externs[vm->code[pc].operand];
    ext.fn(vm);
    NEXT();
  }
  
  op_halt: return;
  
  #undef DISPATCH
  #undef NEXT
}

static void print_bytecode(VM* vm) {
  const char* names[] = {"CONST", "LOAD", "ADD", "CALL", "RETURN", "EXTERN", "HALT"};
  
  printf("bytecode:\n");
  for (int i = 0; i < vm->code_size; i++) {
    printf("%3d: %-8s %d (0x%02x 0x%02x)\n", 
         i, names[vm->code[i].op], vm->code[i].operand,
         vm->code[i].op, vm->code[i].operand);
  }
  printf("\n");
  
  printf("hex dump:\n");
  for (int i = 0; i < vm->code_size; i++) {
    printf("%02x %02x ", vm->code[i].op, vm->code[i].operand);
    if ((i + 1) % 8 == 0) printf("\n");
  }
  if (vm->code_size % 8 != 0) printf("\n");
  printf("\n");
}

static void vm_free(VM* vm) {
  for (int i = 0; i < vm->func_count; i++) {
    free(vm->functions[i].name);
    for (int j = 0; j < vm->functions[i].params; j++) {
      free(vm->functions[i].param_names[j]);
    }
    free(vm->functions[i].param_names);
  }
  free(vm->functions);
  free(vm->externs);
  free(vm->code);
  free(vm->stack);
  free(vm->call_stack);
  free(vm);
}

#endif
