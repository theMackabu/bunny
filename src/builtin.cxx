#include <stdio.h>
#include <string.h>

#include "builtin.h"
#include "modules/bunny.h"
#include "modules/utils.h"

bunny_t console_log(VM* vm, bunny_t* args, int argc) {
  each_arg(i, args, argc) {
    if (i > 0) printf(" ");
    printf("%s", bunny_to_string(&vm->arena, args[i]));
  }
  printf("\n");
  return Bunny::nil();
}

bunny_t fn_gc_info(VM* vm, bunny_t* args, int argc) {
  int count = 0;
  Obj* o = vm->gc.objects;
  while (o) { count++; o = o->next; }
  
  bunny_t obj = Bunny::object(vm, 8);
  Bunny::set(obj, Bunny::string(vm, "bytes"), Bunny::num((double)vm->gc.bytes_allocated));
  Bunny::set(obj, Bunny::string(vm, "threshold"), Bunny::num((double)vm->gc.next_gc));
  Bunny::set(obj, Bunny::string(vm, "objects"), Bunny::num(count));
  
  return obj;
}

bunny_t fn_gc_collect(VM* vm, bunny_t* args, int argc) {
  size_t before = vm->gc.bytes_allocated;
  gc_collect(vm);
  size_t after = vm->gc.bytes_allocated;
  return Bunny::num((int)(before - after));
}