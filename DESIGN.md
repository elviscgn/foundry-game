# The rulebook

You are the president of a broke little island country. You find what is in the ground, link it to factories and ports, get rich on exports, and end up the most powerful nation in the world. Seen from above, single player, built for one Mac.

## The main rule
**Find it, link it, watch it come alive.** The fun is finding materials and connecting them so a factory runs. You never operate the factory yourself.

**Before anything bigger gets built, the first 20 minutes must be fun:** find iron, place a mine, draw a road to the pier, watch the first truck go, get paid, grow.

## Decided
- **View.** From above, like Cities: Skylines: a tilted camera that turns and zooms down to street level. Not locked isometric. First person is for dropping in: walking your streets, flying a jet.
- **Factories.** Whole buildings that run themselves. You choose where they go, what feeds them and when to upgrade. No belts or machines to lay out. Roads, rails and ships are the links.
- **War.** Bombing cuts links: hit a bridge or a steelworks and everything after it stops. The same can happen to you. Flying is simple and arcade-like.
- **Digging.** Real 3D ground with ore inside. Digging by hand is optional and about 1% of the game; the same code makes mines, tunnels and bomb craters.
- **Goods.** Every unit is in one real place: mine, truck, warehouse, factory, ship. Nothing teleports, nothing appears from nowhere.
- **Money.** Every coin comes from someone. Wages are spent in shops; exports bring in foreign money.
- **Prices.** Supply and demand. Flooding a market lowers its price, which pushes you towards better goods.
- **People.** Each has a home, a job, a wage and a mood. They are counted in groups; only those near the camera are drawn as bodies.
- **Rivals.** Same rules for money and goods as you. No cheating.
- **Losing.** Debt, strikes, blockades, invasion. You can lose what you built and climb back.
- **Look.** Bright, chunky and tropical, always sunny: thick jungle, layered stone, a proper town and port. No night.
- **Menus.** Drawn straight onto the world: no boxes, white letters, thin lines, one red. Every word must be readable on any background: `--shots` measures it (at least 4.5:1 for small letters, 3:1 for big ones).
- **Worlds.** Diverse, made from a kind and a number: Red coast, Island chain, Volcano, Dry canyons, Stone towers, Pine fjords. Each has its own mix of iron, copper and coal, so what you lack decides who you trade with or fight.

## The climb
1. Broke: one small mine, one road, a foreign ship that pays badly.
2. Boss: more mines, trucks, your own warehouse.
3. Industrialist: iron and coal into steel, a real port.
4. Power: rails, trade deals, jets, an army.
5. World: rivals, war, number one.

## Order of work
One thing at a time; nothing new until the last thing is solid: camera from above, then roads and a mine, then trucks and money, then steel, then a jet, bombs and one enemy island. Start with about 5 goods. Prices must settle in a long automatic test before more are added.

## Built so AI can debug it
Everything must be checkable without a person: runs without a window, takes its own pictures, replays a real session exactly, swaps code while running. Every new system gets the same, plus a test that nothing is created or lost.
