# The rulebook

You are the president of Zanzibar, in a world where it stayed independent. It is broke and has nothing in the ground. You get rich like Singapore did, by being smart: trade, processing, skills and position. You end up the most powerful nation in the world. Seen from above, single player, built for one Mac.

## The main rule
**Find it, link it, watch it come alive.** The fun is finding materials and connecting them so a factory runs. You never operate the factory yourself.

**Before anything bigger gets built, the first 20 minutes must be fun:** plant cloves, draw a road to the port, watch the first truck go, get paid, grow.

## Decided
- **Where.** The real world. Home is Zanzibar: real coastline and hills, shrunk to fit, with Stone Town, the port and the clove hills where they really are. The rest of the Earth is a map for trade, rivals and war; a place is only built in 3D when you go there.
- **No ore at home. No cheating.** Zanzibar has no iron, copper or coal. Materials are found abroad and bought, dealt for or fought for. Your edge is what you do with them: a better port, better factories, better-trained people, better deals. Every shortage must have a smart way out, not only a rich one.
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
- **Worlds.** Diverse, made from a kind and a number: Red coast, Island chain, Volcano, Dry canyons, Stone towers, Pine fjords. Each has its own mix of iron, copper and coal, so what a place has decides why you trade with it or fight over it. These are for places abroad; home is Zanzibar.

## The climb
1. Broke: cloves, one road, a foreign ship that pays badly.
2. Trader: a port others want to use. Buy cheap, store, sell on.
3. Maker: import iron and coal, export steel, then better goods. Schools make the better goods possible.
4. Hub: the ships, money and skills of the region run through you. Mines and gas abroad, jets, an army.
5. World: rivals, war, number one.

## Order of work
One thing at a time; nothing new until the last thing is solid: camera from above (done), then the Zanzibar island (done: 1 metre in the game is 22 real ones, and Stone Town is drawn bigger than its share so you can walk it), then a clove farm and roads, then trucks and money, then the world map and trade, then steel, then a jet, bombs and one enemy. Start with about 5 goods. Prices must settle in a long automatic test before more are added.

## Built so AI can debug it
Everything must be checkable without a person: runs without a window, takes its own pictures, replays a real session exactly, swaps code while running. Every new system gets the same, plus a test that nothing is created or lost.
