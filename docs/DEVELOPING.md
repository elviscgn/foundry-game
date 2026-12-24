# Working on Foundry

The rules of the game are in [DESIGN.md](../DESIGN.md). The first start fetches the two fonts from Fontshare, because their licence does not allow sharing the files here.

- Edit anything in `src/` except `host.m`, or anything in `shaders/`, while it runs and it changes live.
- Every island saves itself to `saves/` every 20 seconds and when you quit, and the last one you played opens next time. `./build/foundry --world 2 7` opens Volcano number 7.
- `make test`: tests with memory checkers on, four parts at a time. One part: `./build/test menus FROM TO` (or `play`, `build`, `foot`, `dig`, `camera`, `worlds KIND HOW_MANY`). The simulation has its own: `./build/country books` (or `loops`, `routes`, `siren`, `bombs`, `same STEPS`).
- `tools/market.c`: a pretend economy for trying out price rules; how to run it is at the top of the file.
- `tools/world.c`: ten pretend countries that trade and fight over the 15 items, to test price rules and judge every item; run it the same way. Add `-DREAL` for the game's own 48 countries.
- `src/countries.h`: the 48 countries: size, skills, what is in the ground, provinces.
- `make speed`: the simulation speed test, with a race between C, NEON and assembly. `./build/speed race` for only the race. Keep the Mac quiet while it runs, and compare only runs in the same power mode.
- `./build/foundry --drive`: the game plays itself with real clicks and checks what they did, in a window that never shows, so you can keep working. Only `--bench` needs a window on top of everything: run it only when nobody is using the Mac.
- `./build/foundry --shots`: pictures into `build/shots`, with drawing time and how readable the letters are. `--shots folder kind seed above,port 1280x800` for some of them; a number after that lets a pretend player (`src/pilot.c`) play so many minutes first. `--bench 30`: smoothness. `--drive`: the game plays itself with real clicks and keys and checks what they did (opens a window for about 80 seconds, and works behind other windows). `--replay build/previous.rec`: re-run a past session.
- `./build/foundry --shots folder 6 1 film-earth 480x300 14`: a moving picture, one file for each frame, without opening a window. `film-trade` is the port at work.
- `make app`: puts Foundry.app in your own Applications folder.
