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
build/home.o: assets/zanzibar.bin
build/foundry: src/host.m $(HEAD)
	@mkdir -p build
	@$(CC) $(CFLAGS) -fobjc-arc -o $@ src/host.m -framework Cocoa -framework Metal -framework QuartzCore
test: $(GAME) tests/test.c all
	@./build/foundry --savetest
	@$(CC) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=all -o build/test $(GAME) tests/test.c $(TEXT)
	@printf '%s\n' 'worlds 0 2' 'worlds 1 2' 'worlds 2 2' 'worlds 3 2' 'worlds 4 2' 'worlds 5 2' 'worlds 6 1' foot dig camera 'menus 0 2' 'menus 2 4' 'menus 4 6' 'menus 6 7' | xargs -P 4 -L 1 ./build/test
.PHONY: all test
