# gen.py - generate a project with N small C files, each including a few shared headers.
import os, sys
N = int(sys.argv[1])
os.makedirs("src", exist_ok=True)
os.makedirs("include", exist_ok=True)
for h in range(20):
    with open(f"include/h{h}.h", "w") as f:
        f.write(f"#pragma once\nstatic inline int h{h}(int x) {{ return x * {h + 1} + {h}; }}\n")
for i in range(N):
    with open(f"src/f{i}.c", "w") as f:
        incs = "".join(f'#include "h{(i + k) % 20}.h"\n' for k in range(3))
        calls = " + ".join(f"h{(i + k) % 20}(x)" for k in range(3))
        f.write(f"{incs}int f{i}(int x) {{ return {calls}; }}\n")
with open("src/main.c", "w") as f:
    f.write("#include <stdio.h>\n")
    f.write("".join(f"int f{i}(int);\n" for i in range(N)))
    f.write("int main(void) { long s = 0;\n")
    f.write("".join(f"  s += f{i}({i});\n" for i in range(N)))
    f.write('  printf("%ld\\n", s); return 0; }\n')
with open("CMakeLists.txt", "w") as f:
    f.write("cmake_minimum_required(VERSION 3.20)\nproject(big C)\nfile(GLOB SRCS src/*.c)\n"
            "add_executable(big ${SRCS})\ntarget_include_directories(big PRIVATE include)\n")
