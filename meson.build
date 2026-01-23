project('bunny', 'cpp', default_options: [
  'buildtype=release',
  'optimization=3',
  'cpp_std=gnu++23',
  'default_library=static',
  'b_lto=true',
  'b_lto_threads=8',
  'strip=true'
], version: '0.1.1')

include = include_directories('include')
src_stb = include_directories('src', 'src/modules')

sources = run_command('sh', '-c', 
  'cd "$MESON_SOURCE_ROOT" && ls src/*.cxx',
  check: true
).stdout().strip().split()

executable('bunny',
  files(sources),
  include_directories: [include, src_stb],
  cpp_args: ['-Wno-c99-designator'],
)
