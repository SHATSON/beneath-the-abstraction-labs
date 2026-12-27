# Makefile - the same project, with automatic header dependencies and a build directory.
# not ?=: make predefines CC = cc, so ?= would never apply
CC       := gcc
CFLAGS   ?= -O2 -Wall
# -MMD: write build/x.d listing every header x.c included; -MP: tolerate deleted headers
CPPFLAGS += -MMD -MP
LDLIBS   += -lm
BUILD    ?= build

SRCS := $(wildcard src/*.c)
OBJS := $(SRCS:src/%.c=$(BUILD)/%.o)

$(BUILD)/app: $(OBJS)
	$(CC) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(BUILD)/%.o: src/%.c | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD):
	mkdir -p $@

# the dependency files from the last build, if any (none on the first build: hence '-')
-include $(OBJS:.o=.d)

clean:
	rm -rf $(BUILD)
.PHONY: clean
