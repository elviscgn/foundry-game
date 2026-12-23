# Rules for this game

Read `DESIGN.md` first: it is what the game is, as agreed with the player.

- C for logic, Metal for drawing, `src/host.m` is the only Objective-C. No outside packages.
- A normal change must rebuild in under 2 seconds. If it doesn't, stop features and fix that.
- Every fact lives in one place. Everything that must survive a reload lives in `State`; bump `STATE_VERSION` when its layout changes.
- Every fixed bug gets a test in `tests/test.c`. Run `make test` before committing.
- Same inputs must give the same result: no clock or `rand()` in game code, so recordings replay.
- Handwrite NEON or assembly only where it is measured to win against the C version, and keep the C version as the check.
- Look: `--shots`, then actually look at the pictures. Targets: locked 60 FPS, GPU under 8 ms, cool Mac.
