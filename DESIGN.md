# The rulebook

You are the president of Zanzibar, in a world where it stayed independent. It is broke and has nothing in the ground. You get rich like Singapore did, by being smart: trade, processing, skills and position. You end up the most powerful nation in the world. Seen from above, single player, built for one Mac.

## The main rule
**Find it, link it, watch it come alive.** The fun is finding materials and connecting them so a factory runs. You never operate the factory yourself.

**Before anything bigger gets built, the first 20 minutes must be fun:** plant cloves, draw a road to the port, watch the first truck go, get paid, grow.

## Decided
- **Where.** The real world. Home is Zanzibar: real coastline and hills, shrunk to fit, with Stone Town, the port and the clove hills where they really are. There is one map: zoom out from the island and you are looking at the real Earth, where trade, rivals and war happen. A place is only built in 3D when you go there.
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
- **Menus.** Drawn straight onto the world: no boxes, white letters, thin lines, round white buttons that turn red when on. Places that matter get a white icon pin; villages only a name. Every word must be readable on any background: `--shots` measures it (at least 4.5:1 for small letters, 3:1 for big ones).
- **Worlds.** Diverse, made from a kind and a number: Red coast, Island chain, Volcano, Dry canyons, Stone towers, Pine fjords. Each has its own mix of iron, copper and coal, so what a place has decides why you trade with it or fight over it. These are for places abroad; home is Zanzibar.

## The climb
1. Broke: cloves, one road, a foreign ship that pays badly.
2. Trader: a port others want to use. Buy cheap, store, sell on.
3. Maker: import iron and coal, export steel, then better goods. Schools make the better goods possible.
4. Hub: the ships, money and skills of the region run through you. Mines and gas abroad, jets, an army.
5. World: rivals, war, number one.

## Taken from StateCraft and Industrialise
Both are read-only reference. We take ideas, lessons and map data, never code.

**From StateCraft**
- The real Earth map, with real mineral sites sized by real reserves (its data came from the US Geological Survey; keep the credits). Oil, gas, coal and uranium shares there are estimates.
- Rankings: money, exports, people, power, army, industry. This is how you see yourself climb to number one.
- Steel is stored power: upgrades cost steel, and tearing a building down gives 80% back. What you build in peace is what you can turn into guns.
- War for a province is a race to a score, decided by force, equipment and supply, not luck. Ammunition, food and fuel really get used. Losing your capital hurts most; your last province gets one last stand.
- Rivals have styles you can learn, show their build-up, warn before they invade and need a reason. Selling weapons to someone else's war is a good way to get rich.
- Loans, bonds and going broke.

**From Industrialise**
- Foreign buyers fill up: each wants different goods, pays a different price and takes only so much. Trade deals open them further, and rival sellers push prices down.
- The advisor: finds the real cause of a problem ("no coal, because the road is full"), ranks by money lost and has a Show button that takes you there. An upgrade warns you when it won't fix anything.
- Schools raise skills, and skills unlock better factories.
- Bigger ports, wider roads, better trucks, and upgrades you can queue. Widening a road never closes it.
- Approval, elections and strikes. Disasters come with a hint in the news first, and hurt less as you get richer.
- News made from what really happened in your world. A credit rating, and a status that climbs from poor to advanced.

**Mistakes they already paid for**
- Too many goods: StateCraft had 112, prices jumped between lowest and highest, and about half its factory levels stood idle. A good earns its place only if someone keeps needing to buy it.
- Coal mines needed power and power needed coal, so both stopped. Every loop like that needs a way to start again from nothing.
- Trucks: send useful loads, not crumbs; give every buyer a turn; reserve space at the other end before leaving; don't always pick the nearest seller.
- No invented buyers, no fixed shares of the economy, no money from nowhere.

**Left out for now:** currencies, investment funds, share prices, most of the policy sliders.

## The simulation must be fast from day one
- People, trucks and goods are plain numbers packed tightly together, and many are updated at once. Most are updated a few times a second at most, never all in the same frame.
- **Speed test first.** Before any gameplay sits on it, a pretend country must run on this Mac: 100,000 people and 5,000 vehicles in under 2 ms of each 16.7 ms frame. If it misses, fix that first. It stays in the tests, so nothing can slowly make it worse.
- **It passes.** Measured on 24 December 2026 on this M1, on one fast core: about 0.06 ms a step at full power and 0.1 ms in Low Power Mode (the clock drops from about 3.2 to 2 GHz), also when a siren sends everyone home at once or 60 roads are bombed. The slowest steps stayed under 0.4 ms with other programs busy. Simple C goes over 2 ms now and then in Low Power Mode. Most of the time goes to planning routes, not to people. `make test` fails above 0.6 ms.
- **The fair race** (microseconds at full power, every version tuned as far as it would go, `make speed`):

| Loop | Simple C | Tuned C | NEON | Assembly | In the game |
|---|---|---|---|---|---|
| Moving people | 38 | 9.3 | 7.7 | 7.7 | NEON |
| Hunger and mood | 6.7 | 6.5 | 7.0 | 6.9 | Tuned C |
| Driving | 4.8 | 1.74 | 1.76 | 1.70 | Assembly |
| Planning 32 routes | 628 | 53 | 42.6 | 42.0 | Assembly |
| Picking the way out | 130 | 4.8 | 5.3 | 4.5 | Assembly |

- **What that taught us.** Nearly all of the gain comes from working on many numbers at once with nothing to guess, in any language. Write tuned C first; assembly adds 1 to 7 percent over the best of the others. Hunger and mood wait for memory, so no language helps there. A race has to plan different routes each time, or the processor learns the map by heart and the numbers lie.
- **Left out so far:** drawing any of these people, cars giving way to each other at crossings, and Zanzibar's own roads. A car blocked for 10 seconds squeezes into a full road, so that traffic can never lock up for good.
- The hottest loops get handwritten NEON or assembly wherever that measures faster than C. The C version stays as the check that the answer is the same.

## Order of work
One thing at a time; nothing new until the last thing is solid: camera from above (done), then the Zanzibar island (done: 1 metre in the game is 22 real ones, and Stone Town is drawn bigger than its share so you can walk it), then the simulation speed test (done), then a clove farm and roads, then trucks and money, then the world map, trade and rankings, then steel, then a jet, bombs and one enemy. Start with about 5 goods. Prices must settle in a long automatic test before more are added.

## Built so AI can debug it
Everything must be checkable without a person: runs without a window, takes its own pictures, replays a real session exactly, swaps code while running. Every new system gets the same, plus a test that nothing is created or lost.
