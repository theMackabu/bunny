#include <stdio.h>
#include <string.h>

#include "utils.h"
#include "runtime.h"

static bunny_t fn_print(VM* vm, bunny_t* args, int argc) {
  each_arg(i, args, argc) {
    if (i > 0) printf(" ");
    printf("%d", arg(i));
  }
  return Bunny.nil();
}

static bunny_t fn_println(VM* vm, bunny_t* args, int argc) {
  each_arg(i, args, argc) {
    if (i > 0) printf(" ");
    printf("%d", arg(i));
  }
  printf("\n");
  return Bunny.nil();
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
  
  Module* root = Bunny.init(source);  
  Module* std = Bunny.module(root, "std");
  Module* io = Bunny.module(std, "io");
  
  Bunny.fn(io, "print", fn_print);
  Bunny.fn(io, "println", fn_println);
  Bunny.compile(); if (debug) Bunny.debug();
  
  Bunny.run();
  Bunny.free();
  
  return EXIT_SUCCESS;
}
