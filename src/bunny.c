#include <stdio.h>
#include <string.h>

#include "std.h"
#include "utils.h"
#include "runtime.h"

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
  Bunny.global("this", Bunny.module_obj(root));

  Module* std = Bunny.module(root, "Bunny");
  Module* mem = Bunny.module(std, "mem");
  
  Bunny.fn(mem, "stress", fn_stress_gc);
  Bunny.fn(mem, "info", fn_gc_info);
  Bunny.fn(mem, "collect", fn_gc_collect);

  Module* console = Bunny.module(root, "console");
  Bunny.fn(console, "log", console_log);
  
  Bunny.global("console", Bunny.module_obj(console));
  Bunny.global("Bunny", Bunny.module_obj(std));
  
  if (!Bunny.compile()) { Bunny.free(); return EXIT_FAILURE; }
  if (debug) Bunny.debug();
  
  double vm_start = debug ? get_time_ms() : 0;
  Bunny.run();
  if (debug) printf("vm execution: %.3fms\n", get_time_ms() - vm_start);

  Bunny.free(); return EXIT_SUCCESS;
}
