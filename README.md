# Foundry

Start poor on a red-earth island, end up running the world. C and Metal, built for one M1 Mac.

Run it: `./play`

**From above**

| Do | Does |
|---|---|
| Drag, or WASD | Move over the island (Shift is faster) |
| Scroll or pinch | Zoom towards the cursor |
| Right-drag, or Q and E | Turn and tilt |
| Tab | Drop in where the cursor points, and back up again |

**On foot**

| Key | Does |
|---|---|
| Hold click | Dig |
| WASD, Space | Walk, jump |
| Double-tap W, or Ctrl | Sprint until you let go of W |
| Shift | Sneak |
| G | Admin mode on/off |
| Double-tap Space (admin) | Fly on/off. Space up, Shift down, sprint to go fast |
| Esc / click | Free the mouse / look around again |

1, 2, 3, 4 switch the land look. Cmd-F is full screen, Cmd-Q quits.

- Edit `src/game.c`, `src/world.c`, `src/dig.c`, `src/camera.c` or `shaders/scene.metal` while it runs and it changes live.
- Your island saves itself to `saves/` every 20 seconds and when you quit. `./build/foundry --new` starts over and keeps the old one.
- `make test`: tests with memory checkers on.
- `./build/foundry --shots`: pictures into `build/shots`. `--bench 30`: smoothness. `--replay build/previous.rec`: re-run a past session.
