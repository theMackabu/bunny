#ifndef VM_TYPES_H
#define VM_TYPES_H

#include <stdio.h>
#include "mem.h"

typedef enum {
  OP_CONST,
  OP_STR_IMM,
  OP_LOADK,
  OP_LOAD,
  OP_ADD,
  OP_CALL,
  OP_RETURN,
  OP_EXTERN,
  OP_HALT
} Opcode;

typedef enum {
  VAL_NIL,
  VAL_INT,
  VAL_OBJ
} ValType;

typedef struct bunny_t {
  ValType type;
  union {
    int i;
    Obj* obj;
  } as;
} bunny_t;

typedef struct {
  Opcode op;
  int64_t operand;
} Instruction;

typedef struct bunny_t bunny_t;

typedef struct {
  char* name;
  int addr;
  int params;
  char** param_names;
  bunny_t* constants;
  int const_count;
  int const_cap;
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

typedef struct ObjString {
  Obj header;
  uint32_t hash;
  size_t len;
  char data[];
} ObjString;

typedef struct ObjArray {
  Obj header;
  int count;
  int cap;
  bunny_t* items;
} ObjArray;

typedef struct {
  ObjString** entries;
  int count;
  int cap;
} StringTable;

struct VM {
  Instruction* code;
  bunny_t* stack;
  int* call_stack;
  Function* functions;
  Module root;
  cfunc** cfuncs;
  StringTable strings;
  int cfunc_count;
  int cfunc_cap;
  int code_size;
  int entry_point;
  int sp;
  int csp;
  int func_count;
  int func_cap;
  const char* error;
  Arena arena;
  GC gc;
};

static inline bunny_t bunny_error(VM* vm, const char* msg) {
  vm->error = msg;
  return (bunny_t){.type = VAL_NIL};
}

static inline bunny_t bunny_num(int v) {
  return (bunny_t){.type = VAL_INT, .as.i = v};
}

static inline bunny_t bunny_nil(void) {
  return (bunny_t){.type = VAL_NIL};
}

static inline bunny_t bunny_obj(Obj* o) {
  return (bunny_t){.type = VAL_OBJ, .as.obj = o};
}

static inline int bunny_as_int(bunny_t v) {
  return v.type == VAL_INT ? v.as.i : 0;
}

static inline int bunny_is_nil(bunny_t v) { return v.type == VAL_NIL; }
static inline int bunny_is_int(bunny_t v) { return v.type == VAL_INT; }
static inline int bunny_is_obj(bunny_t v) { return v.type == VAL_OBJ; }

static inline int bunny_str_eq(ObjString* a, ObjString* b) {
  return a == b;
}

typedef struct {
  Arena* arena;
  char* data;
  size_t len;
  size_t cap;
} BunnyStr;

static inline void bstr_init(BunnyStr* s, Arena* a) {
  s->arena = a;
  s->cap = 64;
  s->len = 0;
  s->data = ARENA_NEW_N(a, char, s->cap);
  s->data[0] = '\0';
}

static inline void bstr_append(BunnyStr* s, const char* str) {
  size_t add = strlen(str);
  if (s->len + add + 1 > s->cap) {
    size_t new_cap = s->cap;
    while (new_cap < s->len + add + 1) new_cap *= 2;
    s->data = ARENA_GROW(s->arena, s->data, s->len, new_cap, char);
    s->cap = new_cap;
  }
  memcpy(s->data + s->len, str, add + 1);
  s->len += add;
}

static inline void bstr_append_int(BunnyStr* s, int v) {
  char buf[32];
  snprintf(buf, sizeof(buf), "%d", v);
  bstr_append(s, buf);
}

static void bunny_to_string_impl(BunnyStr* s, bunny_t val) {
  static void* val_dispatch[] = {
    [VAL_NIL] = &&str_nil,
    [VAL_INT] = &&str_int,
    [VAL_OBJ] = &&str_obj
  };
  
  goto *val_dispatch[val.type];
  
  str_nil: {
    bstr_append(s, "nil");
    return;
  }
  
  str_int: {
    bstr_append_int(s, val.as.i);
    return;
  }
  
  str_obj: {
    Obj* obj = val.as.obj;
    if (!obj) { bstr_append(s, "nil"); return; }
    
    static void* obj_dispatch[] = {
      [OBJ_STRING] = &&str_string,
      [OBJ_ARRAY] = &&str_array
    };
    goto *obj_dispatch[obj->type];
    
    str_string: {
      bstr_append(s, ((ObjString*)obj)->data);
      return;
    }
    
    str_array: {
      ObjArray* arr = (ObjArray*)obj;
      bstr_append(s, "[");
      for (int i = 0; i < arr->count; i++) {
        if (i > 0) bstr_append(s, ", ");
        bunny_to_string_impl(s, arr->items[i]);
      }
      bstr_append(s, "]");
      return;
    }
  }
}

static inline char* bunny_to_string(Arena* a, bunny_t val) {
  BunnyStr s;
  bstr_init(&s, a);
  bunny_to_string_impl(&s, val);
  return s.data;
}

#endif
