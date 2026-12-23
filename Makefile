CC = clang
CFLAGS = -std=gnu11 -mcpu=apple-m1 -O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -Isrc
GAME = src/game.c src/world.c src/dig.c src/camera.c
all: build/foundry build/game.dylib
build/game.dylib: build/game.o build/world.o build/dig.o build/camera.o
	@$(CC) -dynamiclib -o build/game.tmp $^ && mv build/game.tmp $@
build/%.o: src/%.c src/game.h Makefile
	@mkdir -p build
	@$(CC) $(CFLAGS) $(OPT) -c -o $@ $<
# world.c runs once at startup: heavy optimising only made every rebuild slower.
build/world.o: OPT = -O1 -fno-inline-functions
build/foundry: src/host.m src/game.h
	@mkdir -p build
	@$(CC) $(CFLAGS) -fobjc-arc -o $@ src/host.m -framework Cocoa -framework Metal -framework QuartzCore
test: $(GAME) tests/test.c all
	@./build/foundry --savetest
	@$(CC) $(CFLAGS) -fsanitize=address,undefined -fno-sanitize-recover=all -o build/test $(GAME) tests/test.c && ./build/test
.PHONY: all test
