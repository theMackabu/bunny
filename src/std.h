#include <stdio.h>
#include <string.h>

#include "runtime.h"
#include "vm/gc.h"

bunny_t fn_print(VM* vm, bunny_t* args, int argc) {
  each_arg(i, args, argc) {
    if (i > 0) printf(" ");
    printf("%s", bunny_to_string(&vm->arena, args[i]));
  }
  return Bunny.nil();
}

bunny_t fn_println(VM* vm, bunny_t* args, int argc) {
  each_arg(i, args, argc) {
    if (i > 0) printf(" ");
    printf("%s", bunny_to_string(&vm->arena, args[i]));
  }
  printf("\n");
  return Bunny.nil();
}

bunny_t fn_gc_info(VM* vm, bunny_t* args, int argc) {
  int count = 0;
  Obj* o = vm->gc.objects;
  while (o) { count++; o = o->next; }
  
  bunny_t obj = Bunny.object(vm, 8);
  Bunny.set(obj, Bunny.string(vm, "bytes"), Bunny.num((double)vm->gc.bytes_allocated));
  Bunny.set(obj, Bunny.string(vm, "threshold"), Bunny.num((double)vm->gc.next_gc));
  Bunny.set(obj, Bunny.string(vm, "objects"), Bunny.num(count));
  
  return obj;
}

bunny_t fn_gc_collect(VM* vm, bunny_t* args, int argc) {
  size_t before = vm->gc.bytes_allocated;
  gc_collect(vm);
  size_t after = vm->gc.bytes_allocated;
  return Bunny.num((int)(before - after));
}

bunny_t fn_stress_gc(VM* vm, bunny_t* args, int argc) {
  int iters = argc > 0 ? arg(0) : 1000;
  int size = argc > 1 ? arg(1) : 100;
  
  range(i, iters) {
    ObjArray* arr = gc_array(vm, size);
    range(j, size) gc_array_push(arr, Bunny.num(i * size + j));
    
    if (i % 10 == 0) {
      char buf[64];
      snprintf(buf, sizeof(buf), "iter-%d", i);
      gc_string(vm, buf, strlen(buf));
    }
  }
  
  return Bunny.num((int)vm->gc.bytes_allocated);
}