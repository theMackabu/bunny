project('bunny', 'cpp', default_options: [
  'buildtype=release',
  'optimization=3',
  'cpp_std=gnu++23',
  'default_library=static',
  'b_lto=true',
  'b_lto_threads=8',
  'strip=true'
], version: '0.1.1')

stb = include_directories('src')
include = include_directories('include')

sources = run_command('sh', '-c', 
  'cd "$MESON_SOURCE_ROOT" && ls src/*.cxx',
  check: true
).stdout().strip().split()

executable('bunny',
  ['src/bunny.cxx'] + files(sources),
  include_directories: [stb, include],
  cpp_args: ['-Wno-c99-designator'],
)
