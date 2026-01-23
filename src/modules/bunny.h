#ifndef BUNNY_H
#define BUNNY_H

#include "vm/types.h"
#include "vm/gc.h"

namespace Bunny {
  inline bunny_t nil() {
    return bunny_nil();
  }

  inline bunny_t num(double v) {
    return bunny_num(v);
  }

  inline bunny_t string(VM* vm, const char* str) {
    return bunny_str(gc_string(vm, str, strlen(str)));
  }

  inline bunny_t array(VM* vm, int cap) {
    return bunny_arr(gc_array(vm, cap));
  }

  inline bunny_t object(VM* vm, int cap) {
    return bunny_obj((Obj*)gc_object(vm, cap));
  }

  inline void push(bunny_t arr, bunny_t val) {
    ObjArray* a = bunny_as_arr(arr);
    if (a) gc_array_push(a, val);
  }

  inline void set(bunny_t obj, bunny_t key, bunny_t val) {
    ObjObject* o = bunny_as_object(obj);
    if (o) obj_set(o, key, val);
  }

  inline bunny_t get(bunny_t obj, bunny_t key) {
    ObjObject* o = bunny_as_object(obj);
    return o ? obj_get(o, key) : bunny_nil();
  }
}

#endif