CC = clang
CFLAGS = -std=gnu11 -mcpu=apple-m1 -O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -Isrc
GAME = $(wildcard src/*.c)
HEAD = $(wildcard src/*.h)
TEXT = -framework CoreText -framework CoreGraphics -framework CoreFoundation
all: build/foundry build/game.dylib
build/game.dylib: $(GAME:src/%.c=build/%.o)
	@$(CC) -dynamiclib -o build/game.tmp $^ $(TEXT) && mv build/game.tmp $@
build/%.o: src/%.c $(HEAD) Makefile
	@mkdir -p build
	@$(CC) $(CFLAGS) -c -o $@ $<
build/foundry: src/host.m $(HEAD)
	@mkdir -p build
	@$(CC) $(CFLAGS) -fobjc-arc -o $@ src/host.m -framework Cocoa -framework Metal -framework QuartzCore
test: $(GAME) tests/test.c all
	@./build/foundry --savetest
	@$(CC) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=all -o build/test $(GAME) tests/test.c $(TEXT) && ./build/test
.PHONY: all test
