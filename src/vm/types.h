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
} bunny_t;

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
typedef bunny_t (*cfunc_fn)(VM* vm, bunny_t* args, int argc);

typedef struct {
  const char* name;
  const char* path;
  cfunc_fn call;
} cfunc;

typedef struct Module Module;

struct Module {
  char* name;
  Module* children;
  int child_count;
  int child_cap;
  cfunc** funcs;
  int func_count;
  int func_cap;
};

struct VM {
  Instruction* code;
  bunny_t* stack;
  int* call_stack;
  Function* functions;
  Module root;
  cfunc** cfuncs;
  int cfunc_count;
  int cfunc_cap;
  int code_size;
  int entry_point;
  int sp;
  int csp;
  int func_count;
  const char* error;
};

static inline bunny_t bunny_error(VM* vm, const char* msg) {
  vm->error = msg;
  return (bunny_t){0};
}

static inline bunny_t bunny_num(int v) { return (bunny_t){v}; }
static inline bunny_t bunny_nil(void) { return (bunny_t){0}; }

#endif
