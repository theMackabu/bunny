project('bunny', 'c', default_options: [
  'buildtype=release',
  'optimization=3',
  'c_std=gnu23',
  'default_library=static',
  'b_lto=true',
  'b_lto_threads=8',
  'strip=true'
], version: '0.1.0',)

executable('bunny',
  'src/bunny.c',
  include_directories: include_directories('src/modules', 'src'),
)
