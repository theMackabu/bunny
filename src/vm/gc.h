#ifndef VM_GC_H
#define VM_GC_H

#include "vm/types.h"
#include "modules/utils.h"

#define GC_MIN_HEAP_SIZE (64 * 1024)
#define GC_SHRINK_THRESHOLD 4
#define GC_FWD_LOAD_FACTOR 70

#define FWD_EMPTY ((size_t)~0)
#define FWD_TOMBSTONE ((size_t)~1)

typedef struct {
  Obj** old_ptrs;
  Obj** new_ptrs;
  size_t count;
  size_t capacity;
  size_t mask;
} GCForwardTable;

typedef struct {
  Obj** items;
  size_t count;
  size_t capacity;
} GCWorkQueue;

typedef struct {
  VM* vm;
  Obj* new_list;
  size_t new_bytes;
  GCForwardTable fwd;
  GCWorkQueue work;
} GCContext;

static inline size_t gc_next_pow2(size_t n) {
  n--;
  n |= n >> 1; n |= n >> 2; n |= n >> 4;
  n |= n >> 8; n |= n >> 16;
#if SIZE_MAX > 0xFFFFFFFF
  n |= n >> 32;
#endif
  return n + 1;
}

static inline size_t gc_ptr_hash(Obj* ptr) {
  return ((size_t)ptr >> 3) * 2654435761U;
}

static int fwd_init(GCForwardTable* fwd, size_t estimated) {
  size_t cap = gc_next_pow2(estimated < 64 ? 64 : estimated);
  fwd->old_ptrs = (Obj**)malloc(cap * sizeof(Obj*));
  fwd->new_ptrs = (Obj**)malloc(cap * sizeof(Obj*));
  if (!fwd->old_ptrs || !fwd->new_ptrs) {
    free(fwd->old_ptrs);
    free(fwd->new_ptrs);
    return 0;
  }
  range(i, (int)cap) fwd->old_ptrs[i] = (Obj*)FWD_EMPTY;
  fwd->count = 0;
  fwd->capacity = cap;
  fwd->mask = cap - 1;
  return 1;
}

static int fwd_grow(GCForwardTable* fwd) {
  size_t new_cap = fwd->capacity * 2;
  size_t new_mask = new_cap - 1;
  Obj** new_old = (Obj**)malloc(new_cap * sizeof(Obj*));
  Obj** new_new = (Obj**)malloc(new_cap * sizeof(Obj*));
  if (!new_old || !new_new) {
    free(new_old);
    free(new_new);
    return 0;
  }
  range(i, (int)new_cap) new_old[i] = (Obj*)FWD_EMPTY;
  
  range(i, (int)fwd->capacity) {
    Obj* key = fwd->old_ptrs[i];
    if (key == (Obj*)FWD_EMPTY || key == (Obj*)FWD_TOMBSTONE) continue;
    size_t h = gc_ptr_hash(key) & new_mask;
    while (new_old[h] != (Obj*)FWD_EMPTY) h = (h + 1) & new_mask;
    new_old[h] = key;
    new_new[h] = fwd->new_ptrs[i];
  }
  
  free(fwd->old_ptrs);
  free(fwd->new_ptrs);
  fwd->old_ptrs = new_old;
  fwd->new_ptrs = new_new;
  fwd->capacity = new_cap;
  fwd->mask = new_mask;
  return 1;
}

static inline int fwd_add(GCForwardTable* fwd, Obj* old_ptr, Obj* new_ptr) {
  if (fwd->count * 100 >= fwd->capacity * GC_FWD_LOAD_FACTOR) {
    if (!fwd_grow(fwd)) return 0;
  }
  size_t h = gc_ptr_hash(old_ptr) & fwd->mask;
  while (fwd->old_ptrs[h] != (Obj*)FWD_EMPTY && fwd->old_ptrs[h] != (Obj*)FWD_TOMBSTONE) {
    if (fwd->old_ptrs[h] == old_ptr) {
      fwd->new_ptrs[h] = new_ptr;
      return 1;
    }
    h = (h + 1) & fwd->mask;
  }
  fwd->old_ptrs[h] = old_ptr;
  fwd->new_ptrs[h] = new_ptr;
  fwd->count++;
  return 1;
}

static inline Obj* fwd_lookup(GCForwardTable* fwd, Obj* old_ptr) {
  size_t h = gc_ptr_hash(old_ptr) & fwd->mask;
  range(i, (int)fwd->capacity) {
    Obj* key = fwd->old_ptrs[h];
    if (key == (Obj*)FWD_EMPTY) return NULL;
    if (key == old_ptr) return fwd->new_ptrs[h];
    h = (h + 1) & fwd->mask;
  }
  return NULL;
}

static void fwd_free(GCForwardTable* fwd) {
  free(fwd->old_ptrs);
  free(fwd->new_ptrs);
  fwd->old_ptrs = NULL;
  fwd->new_ptrs = NULL;
  fwd->count = 0;
  fwd->capacity = 0;
}

static int work_init(GCWorkQueue* work, size_t initial) {
  work->items = (Obj**)malloc(initial * sizeof(Obj*));
  if (!work->items) return 0;
  work->count = 0;
  work->capacity = initial;
  return 1;
}

static inline int work_push(GCWorkQueue* work, Obj* obj) {
  if (work->count >= work->capacity) {
    size_t new_cap = work->capacity * 2;
    Obj** new_items = (Obj**)malloc(new_cap * sizeof(Obj*));
    if (!new_items) return 0;
    memcpy(new_items, work->items, work->count * sizeof(Obj*));
    free(work->items);
    work->items = new_items;
    work->capacity = new_cap;
  }
  work->items[work->count++] = obj;
  return 1;
}

static inline Obj* work_pop(GCWorkQueue* work) {
  if (work->count == 0) return NULL;
  return work->items[--work->count];
}

static void work_free(GCWorkQueue* work) {
  free(work->items);
  work->items = NULL;
  work->count = 0;
  work->capacity = 0;
}

static inline size_t gc_obj_size(Obj* obj) {
  static void* dispatch[] = {
    [OBJ_STRING] = &&size_string,
    [OBJ_ARRAY] = &&size_array,
    [OBJ_SLOTTED] = &&size_slotted,
    [OBJ_OBJECT] = &&size_object,
    [OBJ_CFUNC] = &&size_cfunc
  };
  goto *dispatch[obj->type];
  
  size_string: {
    ObjString* str = (ObjString*)obj;
    return sizeof(ObjString) + str->len + 1;
  }
  
  size_array: return sizeof(ObjArray);
  size_slotted: return sizeof(ObjSlotted);
  size_object: return sizeof(ObjObject);
  size_cfunc: return sizeof(ObjCFunc);
}

static Obj* gc_copy_obj(GCContext* ctx, Obj* old);

static bunny_t gc_update_val(GCContext* ctx, bunny_t val) {
  if (!is_heap_type(val)) return val;
  uint8_t t = vtype(val);
  
  Obj* obj = bunny_as_obj(val);
  if (!obj) return val;
  
  Obj* new_obj = gc_copy_obj(ctx, obj);
  if (!new_obj) return bunny_nil();
  
  if (t == T_STR) return bunny_str((ObjString*)new_obj);
  if (t == T_ARR) return bunny_arr((ObjArray*)new_obj);
  if (t == T_FUNC) return bunny_cfunc((ObjCFunc*)new_obj);
  
  return bunny_obj(new_obj);
}

static Obj* gc_copy_obj(GCContext* ctx, Obj* old) {
  if (!old) return NULL;
  
  Obj* existing = fwd_lookup(&ctx->fwd, old);
  if (existing) return existing;
  
  size_t size = gc_obj_size(old);
  Obj* new_obj = (Obj*)malloc(size);
  if (!new_obj) return old;
  
  memcpy(new_obj, old, size);
  new_obj->next = ctx->new_list;
  new_obj->marked = 0;
  ctx->new_list = new_obj;
  ctx->new_bytes += size;
  
  fwd_add(&ctx->fwd, old, new_obj);
  work_push(&ctx->work, old);
  
  return new_obj;
}

static void gc_process_obj(GCContext* ctx, Obj* old) {
  Obj* new_obj = fwd_lookup(&ctx->fwd, old);
  if (!new_obj) return;
  
  static void* dispatch[] = {
    [OBJ_STRING] = &&done,
    [OBJ_ARRAY] = &&process_array,
    [OBJ_SLOTTED] = &&process_slotted,
    [OBJ_OBJECT] = &&process_object,
    [OBJ_CFUNC] = &&done
  };
  goto *dispatch[old->type];
  
  process_array: {
    ObjArray* old_arr = (ObjArray*)old;
    ObjArray* new_arr = (ObjArray*)new_obj;
    
    if (old_arr->count > 0 && old_arr->items) {
      new_arr->items = (bunny_t*)malloc(sizeof(bunny_t) * old_arr->cap);
      range(i, old_arr->count) {
        new_arr->items[i] = gc_update_val(ctx, old_arr->items[i]);
      }
    }
    goto done;
  }
  
  process_slotted: {
    ObjSlotted* old_s = (ObjSlotted*)old;
    ObjSlotted* new_s = (ObjSlotted*)new_obj;
    range(i, MAX_SLOTS) {
      if (old_s->slot_mask & (1u << i)) {
        new_s->slots[i] = gc_update_val(ctx, old_s->slots[i]);
      }
    }
    goto done;
  }
  
  process_object: {
    ObjObject* old_o = (ObjObject*)old;
    ObjObject* new_o = (ObjObject*)new_obj;
    
    if (old_o->cap > 0 && old_o->entries) {
      new_o->entries = (ObjEntry*)malloc(sizeof(ObjEntry) * old_o->cap);
      range(i, old_o->cap) {
        new_o->entries[i].hash = old_o->entries[i].hash;
        new_o->entries[i].key = gc_update_val(ctx, old_o->entries[i].key);
        new_o->entries[i].value = gc_update_val(ctx, old_o->entries[i].value);
      }
    }
  }
  done:;
}

static void gc_drain_work(GCContext* ctx) {
  Obj* obj;
  while ((obj = work_pop(&ctx->work)) != NULL) {
    gc_process_obj(ctx, obj);
  }
}

static void gc_update_module(GCContext* ctx, Module* mod) {
  mod->obj = gc_update_val(ctx, mod->obj);
  range(i, mod->child_count) {
    gc_update_module(ctx, &mod->children[i]);
  }
}

static size_t gc_compact(VM* vm) {
  if (!vm->gc.objects) return 0;
  
  size_t old_bytes = vm->gc.bytes_allocated;
  size_t estimated = old_bytes / 64;
  if (estimated < 64) estimated = 64;
  
  GCContext ctx = {
    .vm = vm,
    .new_list = NULL,
    .new_bytes = 0
  };
  
  if (!fwd_init(&ctx.fwd, estimated)) {
    return 0;
  }
  
  if (!work_init(&ctx.work, estimated / 4 < 64 ? 64 : estimated / 4)) {
    fwd_free(&ctx.fwd);
    return 0;
  }
  
  range(i, vm->sp) {
    vm->stack[i] = gc_update_val(&ctx, vm->stack[i]);
  }
  
  range(i, vm->globals.count) {
    vm->globals.values[i] = gc_update_val(&ctx, vm->globals.values[i]);
  }
  
  gc_update_module(&ctx, &vm->root);
  
  range(i, vm->strings.cap) {
    ObjString* entry = vm->strings.entries[i];
    if (entry) {
      gc_copy_obj(&ctx, (Obj*)entry);
    }
  }
  
  gc_drain_work(&ctx);
  
  range(i, vm->strings.cap) {
    ObjString* entry = vm->strings.entries[i];
    if (entry) {
      Obj* new_str = fwd_lookup(&ctx.fwd, (Obj*)entry);
      if (new_str) {
        vm->strings.entries[i] = (ObjString*)new_str;
      }
    }
  }
  
  Obj* old_obj = vm->gc.objects;
  while (old_obj) {
    Obj* next = old_obj->next;
    if (old_obj->type == OBJ_ARRAY) {
      ObjArray* arr = (ObjArray*)old_obj;
      free(arr->items);
    } else if (old_obj->type == OBJ_OBJECT) {
      ObjObject* obj = (ObjObject*)old_obj;
      free(obj->entries);
    }
    free(old_obj);
    old_obj = next;
  }
  
  vm->gc.objects = ctx.new_list;
  vm->gc.bytes_allocated = ctx.new_bytes;
  
  size_t new_threshold = ctx.new_bytes * 2;
  if (new_threshold < GC_MIN_HEAP_SIZE) new_threshold = GC_MIN_HEAP_SIZE;
  vm->gc.next_gc = new_threshold;
  
  work_free(&ctx.work);
  fwd_free(&ctx.fwd);
  
  return old_bytes > ctx.new_bytes ? old_bytes - ctx.new_bytes : 0;
}

static inline void gc_collect(VM* vm) {
  gc_compact(vm);
}

static inline void gc_maybe_collect(VM* vm) {
  if (vm->gc.bytes_allocated > vm->gc.next_gc) {
    gc_collect(vm);
  }
}

static inline uint64_t hash_string(const char* chars, size_t len) {
  uint64_t hash = 14695981039346656037ULL;
  size_t i = 0;
  
  for (; i + 8 <= len; i += 8) {
    uint64_t word;
    memcpy(&word, chars + i, 8);
    hash ^= word;
    hash *= 1099511628211ULL;
  }
  
  for (; i < len; i++) {
    hash ^= (uint8_t)chars[i];
    hash *= 1099511628211ULL;
  }
  
  return hash;
}

static inline void strtab_init(StringTable* t) {
  t->entries = NULL;
  t->count = 0;
  t->cap = 0;
}

static inline void strtab_free(StringTable* t) {
  free(t->entries);
  t->entries = NULL;
  t->count = 0;
  t->cap = 0;
}

static inline ObjString* strtab_find(StringTable* t, const char* chars, size_t len, uint64_t hash) {
  if (t->count == 0) return NULL;
  
  uint32_t idx = (uint32_t)(hash & (t->cap - 1));
  for (;;) {
    ObjString* entry = t->entries[idx];
    if (!entry) return NULL;
    if (entry->len == len && entry->hash == hash && memcmp(entry->data, chars, len) == 0) {
      return entry;
    }
    idx = (idx + 1) & (t->cap - 1);
  }
}

static inline void strtab_grow(StringTable* t) {
  int new_cap = t->cap < 8 ? 8 : t->cap * 2;
  ObjString** new_entries = (ObjString**)calloc(new_cap, sizeof(ObjString*));
  
  for (int i = 0; i < t->cap; i++) {
    ObjString* entry = t->entries[i];
    if (!entry) continue;
    uint32_t idx = (uint32_t)(entry->hash & (new_cap - 1));
    while (new_entries[idx]) idx = (idx + 1) & (new_cap - 1);
    new_entries[idx] = entry;
  }
  
  free(t->entries);
  t->entries = new_entries;
  t->cap = new_cap;
}

static inline void strtab_add(StringTable* t, ObjString* str) {
  if (t->count + 1 > t->cap * 0.75) strtab_grow(t);
  
  uint32_t idx = (uint32_t)(str->hash & (t->cap - 1));
  while (t->entries[idx]) idx = (idx + 1) & (t->cap - 1);
  t->entries[idx] = str;
  t->count++;
}

static inline ObjString* gc_string_raw(VM* vm, const char* chars, size_t len) {
  gc_maybe_collect(vm);
  size_t size = sizeof(ObjString) + len + 1;
  ObjString* str = (ObjString*)gc_alloc_obj(&vm->gc, size, OBJ_STRING);
  str->hash = hash_string(chars, len);
  str->len = len;
  memcpy(str->data, chars, len);
  str->data[len] = '\0';
  return str;
}

static inline ObjString* gc_string(VM* vm, const char* chars, size_t len) {
  uint64_t hash = hash_string(chars, len);
  
  ObjString* interned = strtab_find(&vm->strings, chars, len, hash);
  if (interned) return interned;
  
  gc_maybe_collect(vm);
  size_t size = sizeof(ObjString) + len + 1;
  ObjString* str = (ObjString*)gc_alloc_obj(&vm->gc, size, OBJ_STRING);
  str->hash = hash;
  str->len = len;
  memcpy(str->data, chars, len);
  str->data[len] = '\0';
  
  strtab_add(&vm->strings, str);
  return str;
}

static inline ObjArray* gc_array(VM* vm, int cap) {
  gc_maybe_collect(vm);
  ObjArray* arr = GC_NEW(&vm->gc, ObjArray, OBJ_ARRAY);
  arr->count = 0;
  arr->cap = cap;
  arr->items = cap > 0 ? (bunny_t*)malloc(sizeof(bunny_t) * cap) : NULL;
  return arr;
}

static inline void gc_array_push(ObjArray* arr, bunny_t val) {
  if (arr->count >= arr->cap) {
    arr->cap = arr->cap ? arr->cap * 2 : 8;
    arr->items = (bunny_t*)realloc(arr->items, sizeof(bunny_t) * arr->cap);
  }
  arr->items[arr->count++] = val;
}

static inline ObjObject* gc_object(VM* vm, int cap) {
  gc_maybe_collect(vm);
  ObjObject* obj = GC_NEW(&vm->gc, ObjObject, OBJ_OBJECT);
  obj->count = 0;
  obj->cap = cap > 0 ? cap : 8;
  obj->entries = (ObjEntry*)calloc(obj->cap, sizeof(ObjEntry));
  return obj;
}

static inline ObjCFunc* gc_cfunc(VM* vm, cfunc_fn fn, const char* name) {
  gc_maybe_collect(vm);
  ObjCFunc* f = GC_NEW(&vm->gc, ObjCFunc, OBJ_CFUNC);
  f->call = fn;
  f->name = name;
  return f;
}

static inline uint64_t bunny_hash(bunny_t val) {
  uint8_t t = vtype(val);
  if (t == T_STR) {
    ObjString* str = bunny_as_str(val);
    return str ? str->hash : 0;
  }
  if (t == T_NUM) {
    union { double d; uint64_t u; } u = { tod(val) };
    return u.u ^ (u.u >> 32);
  }
  return val;
}

static inline void obj_grow(ObjObject* obj) {
  int old_cap = obj->cap;
  ObjEntry* old_entries = obj->entries;
  
  obj->cap = old_cap * 2;
  obj->entries = (ObjEntry*)calloc(obj->cap, sizeof(ObjEntry));
  
  for (int i = 0; i < old_cap; i++) {
    if (old_entries[i].hash == 0) continue;
    uint64_t hash = old_entries[i].hash;
    int idx = hash & (obj->cap - 1);
    while (obj->entries[idx].hash != 0) {
      idx = (idx + 1) & (obj->cap - 1);
    }
    obj->entries[idx] = old_entries[i];
  }
  free(old_entries);
}

static inline void obj_set(ObjObject* obj, bunny_t key, bunny_t value) {
  if (obj->count >= obj->cap * 3 / 4) obj_grow(obj);
  
  uint64_t hash = bunny_hash(key);
  if (hash == 0) hash = 1;
  
  int idx = hash & (obj->cap - 1);
  while (obj->entries[idx].hash != 0) {
    if (obj->entries[idx].hash == hash) {
      obj->entries[idx].value = value;
      return;
    }
    idx = (idx + 1) & (obj->cap - 1);
  }
  
  obj->entries[idx].hash = hash;
  obj->entries[idx].key = key;
  obj->entries[idx].value = value;
  obj->count++;
}

static inline bunny_t obj_get(ObjObject* obj, bunny_t key) {
  if (obj->count == 0) return bunny_nil();
  
  uint64_t hash = bunny_hash(key);
  if (hash == 0) hash = 1;
  
  int idx = hash & (obj->cap - 1);
  while (obj->entries[idx].hash != 0) {
    if (obj->entries[idx].hash == hash) {
      return obj->entries[idx].value;
    }
    idx = (idx + 1) & (obj->cap - 1);
  }
  return bunny_nil();
}

#endif
