# vecmath/CMakeLists.txt - a library target and what it promises to its users
add_library(vecmath src/vec.c)
target_include_directories(vecmath
    PUBLIC  include                          # users of vecmath need <vecmath/vec.h>
    PRIVATE src)                             # only vecmath's own files see src/
target_compile_options(vecmath PRIVATE -Wall -Wextra)   # our warnings, not imposed on users
find_library(MATH_LIBRARY m)
target_link_libraries(vecmath PUBLIC ${MATH_LIBRARY})   # anyone linking vecmath needs -lm
