# Foundry

Start poor on a red-earth island, end up running the world. C and Metal, built for one M1 Mac.

Run it: `./play`

| Key | Does |
|---|---|
| Click / Esc | Look around / free the mouse |
| WASD, Shift, Space | Walk, run, jump |
| F, then Space / C | Fly, up / down |
| Cmd-F, Cmd-Q | Full screen, quit |

- Edit `src/game.c`, `src/world.c` or `shaders/scene.metal` while it runs and it changes live.
- `make test`: tests with memory checkers on.
- `./build/foundry --shots`: pictures into `build/shots`. `--bench 30`: smoothness. `--replay build/previous.rec`: re-run a past session.
