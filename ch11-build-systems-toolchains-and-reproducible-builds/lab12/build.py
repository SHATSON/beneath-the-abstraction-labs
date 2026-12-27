# build.py - the build description, in plain Python
CFLAGS = "-O2 -Wall"
objs = []
for name in ["main", "vec"]:
    obj = f"build/{name}.o"
    rule(obj, [f"src/{name}.c"],
         f"mkdir -p build && gcc {CFLAGS} -MMD -MF build/{name}.d -c src/{name}.c -o {obj}",
         depfile=f"build/{name}.d")
    objs.append(obj)
rule("build/app", objs, "gcc " + " ".join(objs) + " -lm -o build/app")
