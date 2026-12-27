# meson.build - the same project as Lab 3, plus an external dependency found with pkg-config
project('vecdemo', 'c', version : '1.2.0',
        default_options : ['c_std=c17', 'warning_level=2', 'buildtype=release'])

zlib = dependency('zlib', version : '>=1.2')         # found through pkg-config
m    = meson.get_compiler('c').find_library('m')

vecmath = library('vecmath', 'vecmath/src/vec.c',
                  include_directories : include_directories('vecmath/include', 'vecmath/src'),
                  dependencies : m,
                  version : '1.2.0', soversion : '1')
vecmath_dep = declare_dependency(link_with : vecmath,
                                 include_directories : include_directories('vecmath/include'))

executable('app', 'app/main.c', dependencies : [vecmath_dep, zlib])
test('vec_len_345', executable('test_vec', 'tests/test_vec.c', dependencies : vecmath_dep))
