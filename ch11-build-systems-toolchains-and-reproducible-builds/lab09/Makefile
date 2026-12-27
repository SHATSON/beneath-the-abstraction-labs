# Makefile - build into $(OUT); a static library, then the program
CC      := gcc
CFLAGS  := -O2 -g
OUT     ?= out
SRCDIR  := $(abspath src)

$(OUT)/app: $(OUT)/main.o $(OUT)/libutil.a
	$(CC) $(LDFLAGS) $^ -o $@

$(OUT)/libutil.a: $(OUT)/info.o $(OUT)/add.o
	ar rc $@ $^

$(OUT)/%.o: $(SRCDIR)/%.c | $(OUT)
	$(CC) $(CFLAGS) -c $< -o $@

$(OUT):
	mkdir -p $@
