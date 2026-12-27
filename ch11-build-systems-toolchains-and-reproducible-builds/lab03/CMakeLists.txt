# CMakeLists.txt - top level: a library, a program that uses it, and a test.
cmake_minimum_required(VERSION 3.20)
project(vecdemo VERSION 1.2.0 LANGUAGES C)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)          # write compile_commands.json for tools

add_subdirectory(vecmath)
add_subdirectory(app)

enable_testing()
add_subdirectory(tests)
