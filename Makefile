CC = clang
CFLAGS = -std=gnu11 -mcpu=apple-m1 -O2 -g -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -Isrc
GAME = $(wildcard src/*.c)
SIM = src/sim.c src/hot.c src/fast.S
CHECK = -fsanitize=address,undefined -fno-sanitize-recover=all
TEXT = -framework CoreText -framework CoreGraphics -framework CoreFoundation
FONTS = assets/fonts/switzer-600.woff2
all: $(FONTS) build/foundry build/game.dylib
$(FONTS): # only when they are missing
	@sh tools/fonts.sh
build/game.dylib: $(GAME:src/%.c=build/%.o) build/fast.o
	@$(CC) -dynamiclib -o build/game.tmp $^ $(TEXT) && mv build/game.tmp $@
build/%.o: src/%.c Makefile
	@mkdir -p build
	@$(CC) $(CFLAGS) -MMD -MP -c -o $@ $<
build/%.o: src/%.S Makefile
	@mkdir -p build
	@$(CC) -mcpu=apple-m1 -c -o $@ $<
-include $(wildcard build/*.d) # which shared files each file really uses: only those rebuild it
build/speed: $(SIM) src/sim.h tests/speed.c tests/pretend.h Makefile
	@mkdir -p build
	@$(CC) $(CFLAGS) -o $@ $(SIM) tests/speed.c
build/country: $(SIM) src/sim.h tests/country.c tests/pretend.h Makefile
	@mkdir -p build
	@$(CC) $(CFLAGS) $(CHECK) -o $@ $(SIM) tests/country.c
build/home.o: assets/zanzibar.bin
build/globe.o: assets/earth.bin
build/abroad.o: assets/world.bin
build/foundry: src/host.m Makefile
	@mkdir -p build
	@$(CC) $(CFLAGS) -MMD -MP -MF build/foundry.d -fobjc-arc -o $@ src/host.m -framework Cocoa -framework Metal -framework QuartzCore
build/bake: tools/bake.c src/nations.c src/nations.h src/countries.h
	@mkdir -p build
	@$(CC) $(CFLAGS) -o $@ tools/bake.c
# After a change in nations.c or countries.h: work out the first eight years again.
world: build/bake
	@./build/bake
# The checks run side by side. The speed test comes last and alone, so that nothing slows it down.
test: all build/country build/speed build/bake
	@./build/foundry --savetest
	@$(CC) $(CFLAGS) $(CHECK) -o build/test $(GAME) src/fast.S tests/test.c $(TEXT)
	@printf '%s\n' 'bake check' 'test market' 'test siege' 'test curves' 'test levels' 'test climb' 'test goals' 'test abroad' 'test earth' 'country books' 'test worlds 0 2' 'test worlds 1 2' 'test worlds 2 2' 'test worlds 3 2' 'test worlds 4 2' 'test worlds 5 2' 'test worlds 6 1' 'country same 600' 'country siren' 'country routes' 'country bombs' 'country loops' 'test play' 'test town' 'test boats' 'test build' 'test power' 'test ways' 'test zones' 'test trade' 'test light' 'test train' 'test cement' 'test school' 'test deals' 'test orders 0 2' 'test orders 2 4' 'test farm' 'test names' 'test foot' 'test dig' 'test camera' 'test draw' 'test hand' 'test inventory' 'test visit' 'test purse' 'test touch' 'test meals' 'test haul' 'test war' 'test menus 0 2' 'test menus 2 4' 'test menus 4 6' 'test menus 6 7' | xargs -P 4 -L 1 sh -c './build/"$$0" "$$@"'
	@./build/speed quick
# The long version: every loop raced against the others, and where the time goes.
speed: build/speed
	@./build/speed
# A button for the Dock: Foundry.app in your own Applications folder.
app: all
	@sh tools/app.sh
.PHONY: all test speed world app
