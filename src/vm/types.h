#ifndef VM_TYPES_H
#define VM_TYPES_H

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
} ExternFunc;

struct VM {
  Instruction* code;
  Value* stack;
  int* call_stack;
  Function* functions;
  ExternFunc* externs;
  int code_size;
  int entry_point;
  int sp;
  int csp;
  int func_count;
  int extern_count;
};

#endif
