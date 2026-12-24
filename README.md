# Foundry

Start poor on Zanzibar, end up running the world. C and Metal, built for one M1 Mac.

Run it: `./play` (an Apple silicon Mac with Xcode's command line tools). The first start fetches the two fonts from Fontshare, because their licence does not allow sharing the files here.

**From above**

| Do | Does |
|---|---|
| Swipe with two fingers, drag, or WASD | Move over the island (Shift is faster) |
| Pinch | Zoom towards the cursor. All the way out is the Earth |
| Double-tap with two fingers | Jump in close, and back out |
| Twist with two fingers, or Q and E | Turn |
| Hold Option and swipe | Tilt and turn |
| With a mouse: wheel, right-drag | Zoom, turn and tilt |
| Tab | Drop in where the cursor points, and back up again |
| M | The Earth: 1 Earth, 2 Countries, 3 Minerals, 4 Blueprint, 5 Flat map. M again goes home |
| B | Build: fish factories, roads, lorries, boats, wheat (Zanzibar) |
| P, F | Stop the days, or make them go 2 or 4 times faster |
| 1 | Survey: see the ore underground |
| 2 | Walk: click where you want to land |
| 3 | Islands: home, or another kind of world |
| Click a name | Fly there |
| Esc | Close what is open, or open the menu: Resume, New game, Full screen, Quit. Time stands still |
| H | Hide the menus |
| ` | Show speed |

**On foot**

| Key | Does |
|---|---|
| Hold click | Dig |
| WASD, Space | Walk, jump |
| Double-tap W, or Ctrl | Sprint until you let go of W |
| Shift | Sneak |
| G | Admin mode on/off |
| Double-tap Space (admin) | Fly on/off. Space up, Shift down, sprint to go fast |
| Esc | The menu. Resume looks around again |

Cmd-F is full screen, Cmd-Q quits.

- Edit anything in `src/` except `host.m`, or anything in `shaders/`, while it runs and it changes live.
- Every island saves itself to `saves/` every 20 seconds and when you quit, and the last one you played opens next time. `./build/foundry --world 2 7` opens Volcano number 7.
- `make test`: tests with memory checkers on, four parts at a time. One part: `./build/test menus FROM TO` (or `play`, `build`, `foot`, `dig`, `camera`, `worlds KIND HOW_MANY`). The simulation has its own: `./build/country books` (or `loops`, `routes`, `siren`, `bombs`, `same STEPS`).
- `tools/market.c`: a pretend economy for trying out price rules; how to run it is at the top of the file.
- `tools/world.c`: ten pretend countries that trade and fight over the 15 items, to test price rules and judge every item; run it the same way. Add `-DREAL` for the game's own 48 countries.
- `src/countries.h`: the 48 countries: size, skills, what is in the ground, provinces.
- `make speed`: the simulation speed test, with a race between C, NEON and assembly. `./build/speed race` for only the race. Keep the Mac quiet while it runs, and compare only runs in the same power mode.
- `./build/foundry --drive`: the game plays itself with real clicks and checks what they did, in a window that never shows, so you can keep working. Only `--bench` needs a window on top of everything: run it only when nobody is using the Mac.
- `./build/foundry --shots`: pictures into `build/shots`, with drawing time and how readable the letters are. `--shots folder kind seed above,port 1280x800` for some of them; a number after that lets a pretend player (`src/pilot.c`) play so many minutes first. `--bench 30`: smoothness. `--drive`: the game plays itself with real clicks and keys and checks what they did (opens a window for about 80 seconds, and works behind other windows). `--replay build/previous.rec`: re-run a past session.

**Map data.** `assets/zanzibar.bin` is made by `tools/zanzibar.c` from two free maps:
- Heights: Copernicus DEM GLO-30. © DLR e.V. 2010-2014 and © Airbus Defence and Space GmbH 2014-2018, provided under COPERNICUS by the European Union and ESA; all rights reserved.
- Land cover: ESA WorldCover 2021 v200, CC BY 4.0. © ESA WorldCover project 2021 / Contains modified Copernicus Sentinel data (2021) processed by ESA WorldCover consortium.

`assets/earth.bin` is made by `tools/earth.c`: borders and sea routes descend from Natural Earth (public domain), heights are NOAA's ETOPO1 (Amante and Eakins, 2009), and mineral shares come from the U.S. Geological Survey's Mineral Commodity Summaries 2025 (fuel and uranium are estimates). The coast of home is cut from the same ESA WorldCover map as above.
