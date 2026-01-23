#include <stdio.h>
#include <string.h>

#include "builtin.h"

#include "modules/utils.h"
#include "modules/runtime.h"

static char *read_file(const char *filename, size_t *len) {
  FILE *fp = fopen(filename, "rb");
  if (!fp) return NULL;
  
  fseek(fp, 0, SEEK_END);
  long size = ftell(fp);
  fseek(fp, 0, SEEK_SET);
  
  char *buffer = (char*)malloc(size + 1);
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
  BunnyRuntime bunny;
  
  int debug = 0;
  const char* filepath = NULL;
  
  for (int i = 1; i < argc; i++) {
    if (strcmp(argv[i], "-d") == 0) debug = 1;
    else filepath = argv[i];
  }
  
  if (!filepath) return die("usage: bunny [-d] <file.bn>");
  
  size_t len; char *source = read_file(filepath, &len);
  if (!source) return die("error: could not open '%s'", filepath);
  
  Module* root = bunny.init(source);
  bunny.global("this", bunny.module_obj(root));

  Module* std = bunny.def(root, "Bunny");
  Module* mem = bunny.module(std, "mem");
  
  bunny.fn(mem, "info", fn_gc_info);
  bunny.fn(mem, "collect", fn_gc_collect);

  Module* console = bunny.def(root, "console");
  bunny.fn(console, "log", console_log);
    
  if (bunny.compile() == BunnyRuntime::ERR) { 
    return EXIT_FAILURE; 
  }
  
  if (debug) bunny.debug();
  double vm_start = debug ? get_time_ms() : 0;
  
  if (bunny.run() == BunnyRuntime::ERR) { 
    return EXIT_FAILURE; 
  }
  
  if (debug) {
    printf("vm execution: %.3fms\n", get_time_ms() - vm_start);
  }

  return EXIT_SUCCESS;
}
