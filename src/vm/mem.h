#ifndef VM_MEM_H
#define VM_MEM_H

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct ArenaBlock {
  struct ArenaBlock* next;
  size_t cap;
  size_t used;
  unsigned char data[];
} ArenaBlock;

typedef struct {
  ArenaBlock* head;
  size_t default_block_size;
} Arena;

typedef enum {
  OBJ_STRING,
  OBJ_ARRAY,
  OBJ_SLOTTED,
  OBJ_OBJECT,
  OBJ_CFUNC,
} ObjType;

typedef struct Obj {
  uint8_t type;
  uint8_t marked;
  struct Obj* next;
} Obj;

typedef struct {
  Obj* objects;
  size_t bytes_allocated;
  size_t next_gc;
} GC;

static inline size_t align_up(size_t size, size_t align) {
  return (size + align - 1) & ~(align - 1);
}

static ArenaBlock* arena_new_block(size_t size) {
  ArenaBlock* block = (ArenaBlock*)malloc(sizeof(ArenaBlock) + size);
  block->next = NULL;
  block->cap = size;
  block->used = 0;
  return block;
}

static inline void arena_init(Arena* a, size_t block_size) {
  a->default_block_size = block_size ? block_size : 4096;
  a->head = arena_new_block(a->default_block_size);
}

static inline void arena_free(Arena* a) {
  ArenaBlock* block = a->head;
  while (block) {
    ArenaBlock* next = block->next;
    free(block);
    block = next;
  }
  a->head = NULL;
}

static inline void arena_reset(Arena* a) {
  ArenaBlock* block = a->head;
  while (block) {
    block->used = 0;
    block = block->next;
  }
}

static inline void* arena_alloc(Arena* a, size_t size, size_t align) {
  size = align_up(size, align);
  ArenaBlock* block = a->head;
  
  size_t aligned_used = align_up(block->used, align);
  if (aligned_used + size > block->cap) {
    size_t block_size = a->default_block_size;
    if (size > block_size) block_size = size * 2;
    ArenaBlock* new_block = arena_new_block(block_size);
    new_block->next = a->head;
    a->head = new_block;
    block = new_block;
    aligned_used = 0;
  }
  
  void* ptr = block->data + aligned_used;
  block->used = aligned_used + size;
  return ptr;
}

static inline char* arena_strdup(Arena* a, const char* s) {
  size_t len = strlen(s);
  char* copy = (char*)arena_alloc(a, len + 1, 1);
  memcpy(copy, s, len + 1);
  return copy;
}

static inline void* arena_grow(Arena* a, void* old, size_t old_count, size_t new_count, size_t elem_size, size_t align) {
  void* n = arena_alloc(a, new_count * elem_size, align);
  if (old && old_count) memcpy(n, old, old_count * elem_size);
  return n;
}

#define ARENA_NEW(a, T) ((T*)arena_alloc((a), sizeof(T), _Alignof(T)))
#define ARENA_NEW_N(a, T, n) ((T*)arena_alloc((a), sizeof(T) * (n), _Alignof(T)))
#define ARENA_GROW(a, old, old_n, new_n, T) ((T*)arena_grow((a), (old), (old_n), (new_n), sizeof(T), _Alignof(T)))

static inline void gc_init(GC* gc) {
  gc->objects = NULL;
  gc->bytes_allocated = 0;
  gc->next_gc = 1024 * 1024;
}

static inline void gc_free_all(GC* gc) {
  Obj* obj = gc->objects;
  while (obj) {
    Obj* next = obj->next;
    free(obj);
    obj = next;
  }
  gc->objects = NULL;
  gc->bytes_allocated = 0;
}

struct VM;

static inline void* gc_alloc_obj(GC* gc, size_t size, uint8_t type) {
  Obj* obj = (Obj*)calloc(1, size);
  obj->type = type;
  obj->marked = 0;
  obj->next = gc->objects;
  gc->objects = obj;
  gc->bytes_allocated += size;
  return obj;
}

#define GC_NEW(gc, T, type) ((T*)gc_alloc_obj((gc), sizeof(T), (type)))

#endif
