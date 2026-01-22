#include <stdio.h>
#include <string.h>

#include "utils.h"
#include "runtime.h"

static void fn_println(VM* vm) {
  printf("%d\n", vm_pop(vm).value);
  vm_push(vm, (Value){0});
}

static void fn_squeak(VM* vm) {
  printf("squeak\n");
  vm_push(vm, (Value){0});
}

static char *read_file(const char *filename, size_t *len) {
  FILE *fp = fopen(filename, "rb");
  if (!fp) return NULL;
  
  fseek(fp, 0, SEEK_END);
  long size = ftell(fp);
  fseek(fp, 0, SEEK_SET);
  
  char *buffer = malloc(size + 1);
  if (!buffer) {
    fclose(fp);
    return NULL;
  }
  
  *len = fread(buffer, 1, size, fp);
  fclose(fp);
  buffer[*len] = '\0';
  
  return buffer;
}

int main(int argc, char** argv) {
  *Bunny.start_time = get_time_ms();
  
  int debug = 0;
  const char* filepath = NULL;
  
  for (int i = 1; i < argc; i++) {
    if (strcmp(argv[i], "-d") == 0) debug = 1;
    else filepath = argv[i];
  }
  
  if (!filepath) return die("usage: bunny [-d] <file.bn>");
  
  size_t len; char *source = read_file(filepath, &len);
  if (!source) return die("error: could not open '%s'", filepath);
  
  Bunny.init(source);
  
  Bunny.register_fn("std.io.println", fn_println);
  Bunny.register_fn("bunny.squeak", fn_squeak);
  Bunny.compile(); if (debug) Bunny.debug();
  
  Bunny.run();
  Bunny.free();
  
  return EXIT_SUCCESS;
}
