#ifndef VM_TYPES_H
#define VM_TYPES_H

#include <stdio.h>
#include <stdarg.h>
#include "mem.h"

typedef enum {
  OP_CONST,
  OP_BOOL,
  OP_STR_IMM,
  OP_LOADK,
  OP_LOAD,
  OP_STORE,
  OP_RESERVE,
  OP_ADD,
  OP_SUB,
  OP_MUL,
  OP_DIV,
  OP_MOD,
  OP_EQ,
  OP_LT,
  OP_GT,
  OP_LTEQ,
  OP_GTEQ,
  OP_JMP,
  OP_JMP_FALSE,
  OP_CALL,
  OP_RETURN,
  OP_EXTERN,
  OP_ARRAY,
  OP_INDEX,
  OP_INDEX_SET,
  OP_LENGTH,
  OP_OBJECT,
  OP_OBJ_GET,
  OP_OBJ_SET,
  OP_CALL_VALUE,
  OP_LOAD_GLOBAL,
  OP_STR_CONCAT,
  OP_HALT
} Opcode;

#define NANBOX_PREFIX     0x7FC0000000000000ULL
#define NANBOX_PREFIX_CHK 0x3FEULL
#define NANBOX_TYPE_SHIFT 48
#define NANBOX_TYPE_MASK  0x1F
#define NANBOX_DATA_MASK  0x0000FFFFFFFFFFFFULL

typedef enum {
  T_NUM  = 0,
  T_NIL  = 1,
  T_BOOL = 2,
  T_STR  = 3,
  T_OBJ  = 4,
  T_ARR  = 5,
  T_FUNC = 6,
  T_ERR  = 7,
} ValType;

#define TYPE_FLAG(t) (1u << (t))

#define T_HEAP_MASK    (TYPE_FLAG(T_STR) | TYPE_FLAG(T_OBJ) | TYPE_FLAG(T_ARR) | TYPE_FLAG(T_FUNC))
#define T_FALSY_MASK   (TYPE_FLAG(T_NIL) | TYPE_FLAG(T_BOOL))
#define T_NUMERIC_MASK (TYPE_FLAG(T_NUM))
#define T_TRUTHY_MASK  (~T_FALSY_MASK)

#define is_heap_type(v)    ((TYPE_FLAG(vtype(v)) & T_HEAP_MASK) != 0)
#define is_falsy_type(v)   ((TYPE_FLAG(vtype(v)) & T_FALSY_MASK) != 0)

typedef uint32_t propoff_t;

#define SLOTMASK       (~(((propoff_t) ~0) >> 1))           // 0x80000000 - internal slot marker
#define CONSTMASK      (~(((propoff_t) ~0) >> 1) >> 1)      // 0x40000000 - non-writable
#define ARRMASK        (~(((propoff_t) ~0) >> 1) >> 2)      // 0x20000000 - array index
#define NONCONFIGMASK  (~(((propoff_t) ~0) >> 1) >> 3)      // 0x10000000 - non-configurable
#define FLAGMASK       (SLOTMASK | CONSTMASK | ARRMASK | NONCONFIGMASK)

typedef enum {
  SLOT_NONE = 0,
  
  SLOT_PROTO,       // [[Prototype]] prototype chain
  SLOT_CLASS,       // [[Class]] internal class tag
  
  SLOT_CODE,        // function bytecode pointer
  SLOT_ENV,         // closure environment
  SLOT_ARITY,       // function parameter count
  
  SLOT_BUFFER,      // ArrayBuffer backing store
  SLOT_DATA,        // raw data pointer (DataView, etc.)
  SLOT_BYTEOFF,     // byte offset into buffer
  SLOT_BYTELEN,     // byte length
  
  SLOT_ITER,        // iterator state
  SLOT_NEXT,        // next value cache
  
  SLOT_STATE,       // promise state
  SLOT_RESULT,      // promise result/reason
  SLOT_HANDLERS,    // then/catch handlers
  
  SLOT_EXPORTS,     // module exports object
  SLOT_NAMESPACE,   // module namespace
  
  SLOT_MESSAGE,     // error message
  SLOT_STACK,       // stack trace
  
  SLOT_SIZE,        // collection size
  SLOT_ENTRIES,     // backing store
  
  SLOT_PATTERN,     // regex pattern
  SLOT_FLAGS,       // regex flags
  
  SLOT_MAX = 255
} internal_slot_t;

typedef uint64_t bunny_t;

typedef struct {
  int line;
  int col;
} InstrLoc;

typedef struct {
  Opcode op;
  int64_t operand;
  InstrLoc loc;
} Instruction;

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
  bunny_t obj;
  Module* children;
  int child_count;
  int child_cap;
  cfunc** funcs;
  int func_count;
  int func_cap;
};

typedef struct ObjString {
  Obj header;
  uint64_t hash;
  size_t len;
  char data[];
} ObjString;

typedef struct ObjArray {
  Obj header;
  int count;
  int cap;
  bunny_t* items;
} ObjArray;

#define MAX_SLOTS 16

typedef struct ObjSlotted {
  Obj header;
  uint8_t slot_mask;
  bunny_t slots[MAX_SLOTS];
} ObjSlotted;

typedef struct ObjEntry {
  uint64_t hash;
  bunny_t key;
  bunny_t value;
} ObjEntry;

typedef struct ObjObject {
  Obj header;
  ObjEntry* entries;
  int count;
  int cap;
} ObjObject;

typedef struct ObjCFunc {
  Obj header;
  cfunc_fn call;
  const char* name;
} ObjCFunc;

static inline int obj_has_slot(ObjSlotted* obj, internal_slot_t slot) {
  if (!obj || slot >= MAX_SLOTS) return 0;
  return (obj->slot_mask & (1u << slot)) != 0;
}

static inline bunny_t obj_get_slot(ObjSlotted* obj, internal_slot_t slot) {
  if (!obj || slot >= MAX_SLOTS || !(obj->slot_mask & (1u << slot))) {
    return NANBOX_PREFIX | ((uint64_t)T_NIL << NANBOX_TYPE_SHIFT);
  }
  return obj->slots[slot];
}

static inline void obj_set_slot(ObjSlotted* obj, internal_slot_t slot, bunny_t val) {
  if (!obj || slot >= MAX_SLOTS) return;
  obj->slot_mask |= (1u << slot);
  obj->slots[slot] = val;
}

static inline void obj_clear_slot(ObjSlotted* obj, internal_slot_t slot) {
  if (!obj || slot >= MAX_SLOTS) return;
  obj->slot_mask &= ~(1u << slot);
  obj->slots[slot] = 0;
}

typedef struct {
  ObjString** entries;
  int count;
  int cap;
} StringTable;

typedef struct {
  char** names;
  bunny_t* values;
  int count;
  int cap;
} Globals;

struct VM {
  Instruction* code;
  bunny_t* stack;
  int* call_stack;
  Function* functions;
  Module root;
  cfunc** cfuncs;
  StringTable strings;
  Globals globals;
  int cfunc_count;
  int cfunc_cap;
  int code_size;
  int code_cap;
  int entry_point;
  int sp;
  int csp;
  int func_count;
  int func_cap;
  const char* error;
  Arena arena;
  GC gc;
};

static inline bunny_t tov(double d) {
  union { double d; bunny_t v; } u = {d};
  return u.v;
}

static inline double tod(bunny_t v) {
  union { bunny_t v; double d; } u = {v};
  return u.d;
}

static inline int is_tagged(bunny_t v) {
  return (v >> 53) == NANBOX_PREFIX_CHK;
}

static inline uint8_t vtype(bunny_t v) {
  if (!is_tagged(v)) return T_NUM;
  return (uint8_t)((v >> NANBOX_TYPE_SHIFT) & NANBOX_TYPE_MASK);
}

static inline uint64_t vdata(bunny_t v) {
  return v & NANBOX_DATA_MASK;
}

static inline bunny_t mkval(uint8_t type, uint64_t data) {
  return NANBOX_PREFIX | ((uint64_t)(type & NANBOX_TYPE_MASK) << NANBOX_TYPE_SHIFT) | (data & NANBOX_DATA_MASK);
}

static inline bunny_t bunny_nil(void) {
  return mkval(T_NIL, 0);
}

static inline bunny_t bunny_bool(int b) {
  return mkval(T_BOOL, b ? 1 : 0);
}

static inline bunny_t bunny_num(double v) {
  return tov(v);
}

static inline bunny_t bunny_str(ObjString* s) {
  return mkval(T_STR, (uint64_t)(uintptr_t)s);
}

static inline bunny_t bunny_arr(ObjArray* a) {
  return mkval(T_ARR, (uint64_t)(uintptr_t)a);
}

static inline bunny_t bunny_obj(Obj* o) {
  return mkval(T_OBJ, (uint64_t)(uintptr_t)o);
}

__attribute__((format(printf, 2, 3)))
static inline void vm_error(VM* vm, const char* fmt, ...) {
  char buf[256];
  va_list args;
  va_start(args, fmt);
  vsnprintf(buf, sizeof(buf), fmt, args);
  va_end(args);
  vm->error = arena_strdup(&vm->arena, buf);
}

static inline bunny_t bunny_error(VM* vm, const char* msg) {
  vm_error(vm, "%s", msg);
  return bunny_nil();
}

static inline double bunny_as_num(bunny_t v) {
  return is_tagged(v) ? 0.0 : tod(v);
}

static inline int bunny_as_int(bunny_t v) {
  return (int)bunny_as_num(v);
}

static inline int bunny_as_bool(bunny_t v) {
  return vtype(v) == T_BOOL ? (int)vdata(v) : 0;
}

static inline ObjString* bunny_as_str(bunny_t v) {
  return vtype(v) == T_STR ? (ObjString*)(uintptr_t)vdata(v) : NULL;
}

static inline ObjArray* bunny_as_arr(bunny_t v) {
  return vtype(v) == T_ARR ? (ObjArray*)(uintptr_t)vdata(v) : NULL;
}

static inline Obj* bunny_as_obj(bunny_t v) {
  uint8_t t = vtype(v);
  if (t == T_STR || t == T_OBJ || t == T_ARR || t == T_FUNC) return (Obj*)(uintptr_t)vdata(v);
  return NULL;
}

static inline int bunny_is_nil(bunny_t v) { return vtype(v) == T_NIL; }
static inline int bunny_is_bool(bunny_t v) { return vtype(v) == T_BOOL; }
static inline int bunny_is_num(bunny_t v) { return vtype(v) == T_NUM; }
static inline int bunny_is_str(bunny_t v) { return vtype(v) == T_STR; }
static inline int bunny_is_arr(bunny_t v) { return vtype(v) == T_ARR; }
static inline int bunny_str_eq(ObjString* a, ObjString* b) { return a == b; }

static inline int bunny_is_object(bunny_t v) { 
  return vtype(v) == T_OBJ && ((Obj*)(uintptr_t)vdata(v))->type == OBJ_OBJECT; 
}

static inline int bunny_is_cfunc(bunny_t v) { 
  return vtype(v) == T_FUNC && ((Obj*)(uintptr_t)vdata(v))->type == OBJ_CFUNC; 
}

static inline bunny_t bunny_cfunc(ObjCFunc* f) {
  return mkval(T_FUNC, (uint64_t)(uintptr_t)f);
}

static inline ObjObject* bunny_as_object(bunny_t v) {
  if (vtype(v) != T_OBJ) return NULL;
  Obj* obj = (Obj*)(uintptr_t)vdata(v);
  return obj && obj->type == OBJ_OBJECT ? (ObjObject*)obj : NULL;
}

static inline ObjCFunc* bunny_as_cfunc(bunny_t v) {
  if (vtype(v) != T_FUNC) return NULL;
  Obj* obj = (Obj*)(uintptr_t)vdata(v);
  return obj && obj->type == OBJ_CFUNC ? (ObjCFunc*)obj : NULL;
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
  uint8_t type = vtype(val);
  
  static void* dispatch[] = {
    [T_NUM]  = &&str_num,
    [T_NIL]  = &&str_nil,
    [T_BOOL] = &&str_bool,
    [T_STR]  = &&str_string,
    [T_OBJ]  = &&str_obj,
    [T_ARR]  = &&str_array,
    [T_FUNC] = &&str_func,
    [T_ERR]  = &&str_nil
  };
  
  goto *dispatch[type];
  
  str_num: {
    double d = tod(val);
    if (d == (int)d) bstr_append_int(s, (int)d); else {
      char buf[32];
      snprintf(buf, sizeof(buf), "%.15g", d);
      bstr_append(s, buf);
    }
    return;
  }
  
  str_nil: {
    bstr_append(s, "nil");
    return;
  }
  
  str_bool: {
    bstr_append(s, vdata(val) ? "true" : "false");
    return;
  }
  
  str_string: {
    ObjString* str = bunny_as_str(val);
    if (str) bstr_append(s, str->data);
    else bstr_append(s, "nil");
    return;
  }
  
  str_func: {
    ObjCFunc* fn = bunny_as_cfunc(val);
    bstr_append(s, "<func ");
    bstr_append(s, fn && fn->name ? fn->name : "?");
    bstr_append(s, ">");
    return;
  }
  
  str_obj: {
    ObjObject* obj = bunny_as_object(val);
    if (!obj) { bstr_append(s, "<object>"); return; }
    bstr_append(s, "{");
    int first = 1;
    for (int i = 0; i < obj->cap; i++) {
      if (obj->entries[i].hash != 0) {
        if (!first) bstr_append(s, ", ");
        first = 0;
        bunny_to_string_impl(s, obj->entries[i].key);
        bstr_append(s, ": ");
        bunny_to_string_impl(s, obj->entries[i].value);
      }
    }
    bstr_append(s, "}");
    return;
  }
  
  str_array: {
    ObjArray* arr = bunny_as_arr(val);
    if (!arr) { bstr_append(s, "nil"); return; }
    bstr_append(s, "[");
    for (int i = 0; i < arr->count; i++) {
      if (i > 0) bstr_append(s, ", ");
      bunny_to_string_impl(s, arr->items[i]);
    }
    bstr_append(s, "]");
    return;
  }
}

static inline char* bunny_to_string(Arena* a, bunny_t val) {
  BunnyStr s;
  bstr_init(&s, a);
  bunny_to_string_impl(&s, val);
  return s.data;
}

#endif
