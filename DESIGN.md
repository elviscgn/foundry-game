# The rulebook

You are the president of Zanzibar, in a world where it stayed independent. It is broke and has nothing in the ground. You get rich like Singapore did, by being smart: trade, processing, skills and position. You end up the most powerful nation in the world. Seen from above, single player, built for one Mac.

## The main rule
**Find it, link it, watch it come alive.** The fun is finding materials and connecting them so a factory runs. You never operate the factory yourself.

**Before anything bigger gets built, the first 20 minutes must be fun:** start with fish or wheat, build it, give it power, link it to the port, watch the first truck go, sell, get paid, and see your town grow.

## Decided
- **Where.** The real world. Home is Zanzibar: real coastline and hills, shrunk to fit, with Stone Town, the port and the hills where they really are. It starts poor and it looks poor: a small knot of old stone houses behind your house, thatched and tin-roofed huts round it, and open grass by the port where you will build. There is one map: zoom out from the island and you are looking at the real Earth, where trade, rivals and war happen. A place is only built in 3D when you go there.
- **No ore at home. No cheating.** Zanzibar has no iron, copper or oil. It has the sea, a little farmland and limestone. Materials are found abroad and bought, dealt for or fought for. Your edge is what you do with them: a better port, better factories, better-trained people, better deals. Every shortage must have a smart way out, not only a rich one.
- **View.** From above, like Cities: Skylines: a tilted camera that turns and zooms down to street level. Not locked isometric. First person is for dropping in: walking your streets, flying a jet.
- **Factories.** Whole buildings that run themselves. You choose where they go, what feeds them and when to upgrade. No belts or machines to lay out. Roads, rails and ships are the links.
- **War.** Bombing cuts links: hit a bridge or a steelworks and everything after it stops. The same can happen to you. Flying is simple and arcade-like.
- **Digging.** Real 3D ground with ore inside. Digging by hand is optional and about 1% of the game; the same code makes mines, tunnels and bomb craters.
- **Goods.** Every unit is in one real place: mine, truck, warehouse, factory, ship. Nothing teleports, nothing appears from nowhere.
- **You can fight yourself.** While there is a fight on your land, *Join the fight* puts you behind sandbags at the front, on foot, with a rifle. Every soldier you hit is one you can see, and each stands for several of theirs (`gunner_worth`), so good shooting can turn a fight against twice as many, but not against five times. Behind the sandbags nothing hits you. When you fall you are carried back and may return after 15 seconds; it never costs money. The rules are in `src/gunner.c`. Sounds are real recordings, played softly, never made up in code.
- **Money.** Every coin comes from someone. Wages are spent in shops; exports bring in foreign money.
- **Prices.** Calm, slowly rising, and moved by things you can see. Flooding a market lowers its price, which pushes you towards better goods. The rules are under "Prices and demand".
- **People.** Each has a home, a job, a wage and a mood. They are counted in groups; only those near the camera are drawn as bodies.
- **Rivals.** Same rules for money and goods as you. No cheating.
- **Losing.** Debt, strikes, blockades, invasion. You can lose what you built and climb back.
- **Look.** Bright, chunky and tropical, always sunny: thick jungle, layered stone, a proper town and port. No night.
- **Menus.** No boxes. White words stand straight on the world, with a soft shadow under them, and the buttons are round and coloured. A page fills the screen over the blurred island. Red is what you can do and what is picked, green is a gain, soft red is what is wrong. The colours stand once, in `pen.h`. On the island there are only four things: how your country does, the day and the treasury, one thing to do next, and five big buttons (Build, Sell, Transport, People, World). Everything else is one click away. A page shows one thing at a time, says its price once and stays open until you close it. Pictures are the game's own models. Every word must be readable: at least 4.5 to 1, big letters 3 to 1
- **Start screen and Esc menu.** The game opens on the real port with the logo and four choices: Continue, New game, Full screen, Quit. Esc, or the Menu button, shows the same choices while you play. Time stands still behind both. New game asks first and moves the old island to `saves/old/`: it never deletes one. Four logos are ready (`Face.logo`); the first is used until the player picks.
- **Worlds.** Diverse, made from a kind and a number: Red coast, Island chain, Volcano, Dry canyons, Stone towers, Pine fjords. Each has its own mix of iron, copper and coal (coal is no longer an item: to become oil), so what a place has decides why you trade with it or fight over it. These are for places abroad; home is Zanzibar.

## The climb
0. Broke: the sea, a little farmland, limestone and foreign ships.
1. Survive: fish and bread for everyone, fuel for power, cement. The fishery is the first factory and sells the extra fish abroad.
2. Export money: clothes, which need many workers and little skill. Build a school. First patrol boats.
3. Heavy industry: buy ore and copper, make steel, machines and ammunition. Warships and tanks.
4. Rich country: skilled workers make cars, trucks and electronics. Drones, missiles, air defence, solar farms.
5. Jets, mines abroad, rivals, number one.

Anything you cannot make yet can be bought abroad, for more, from someone who can stop selling.

## The 15 items
Agreed on 24 December 2026, after looking at Offworld Trading Company, Victoria 3, Anno 1800, Workers & Resources and Cities: Skylines 2. Every item is a thing you can picture in a crate, a sack or a tank.

| Item | Made from | Who keeps using it up | When it runs out |
|---|---|---|---|
| Raw fish | Boats at sea | Only the fishery: nobody eats it raw, here or abroad | No cans |
| Canned fish | Raw fish | People, armies, abroad. Keeps for years | People live on bread, armies get weaker |
| Wheat | Farmland, or abroad | Bakeries. Keeps for months | No bread |
| Bread | Wheat | Everyone, every day. Eaten fresh | Hunger, strikes |
| Fuel | Abroad | Trucks, ships, power, cement, steel, the army | Trucks stop, lights go out |
| Cement | Limestone, fuel | Building and repairs | Building stops, roads crack |
| Cotton | Farmland, or abroad | Clothes factories, abroad | Clothes factories stop |
| Clothes | Cotton, many workers | People, the army, abroad | Unhappy people, less export money |
| Iron ore | Abroad, later your mines there | Steelworks | Steelworks stop |
| Copper | Abroad, later your mines there | Machines, electronics, ammunition | All three stop |
| Steel | Iron ore, fuel | Building and repairs, machines, cars and trucks, the army | You cannot grow or arm |
| Machines | Steel, copper | Every factory as old ones wear out, cars and trucks, jets | Factories slow down |
| Ammunition | Steel, copper | Armies, other people's wars. Made to order | You lose |
| Cars and trucks | Steel, machines | People, freight, the army, abroad | Deliveries slow down |
| Electronics | Copper, skilled workers | People, the army, jets, solar farms, abroad | No jets, stuck with cheap goods |

- Farmland is scarce: wheat to feed people or cotton to earn money.
- Not items, but built from them: houses, schools, power stations, solar farms, ships, tanks, jets. If a delivery does not arrive, the work really stops.
- What people want changes as they get richer: food first, then clothes, then electronics and cars.
- Left out because another item does the job or nobody would keep buying it: medicine, furniture, plastics, wood, coal. Oil refining is the first one to add later.

## The 48 countries
Agreed on 24 December 2026: StateCraft's 34, with some giants split and more neighbours for Zanzibar. Size, skills, farmland, what is in the ground and the number of provinces are in `src/countries.h`, the only place that says them.

Who each of them is to you is in that list too, and on every country's page on the map.

- **Few provinces: 150 in all.** 1 for a tiny country, 2 or 3 for most, 6 for a giant. StateCraft had 1,418, about 42 a country, and that made everything slow and fiddly.
- **What is in the ground follows the real world** (U.S. Geological Survey; oil and gas from StateCraft's rough estimates). 30 countries have fuel, 31 iron, 29 copper. The order is real, but the gaps are softened: the game uses the square root of the real share.
- **Tested with exactly these 48** (`tools/world.c` with `-DREAL`, 12 random futures, 22 years counted, four wars at a time, nobody playing): 93% have work, 0.7% hungry days (worst future 0.9%), prices +2.7% a year. Zanzibar: 94% have work, 3.4% hungry days, 5.8% growth, and it climbs from 48th to 45th by itself. With the exact real gaps there are twice as many hungry days (1.6%, Zanzibar 8.4%) and fuel jumps by 12% in its worst month instead of 2%, because Arabia has a third of all fuel and Australis a third of all iron.

## War
- **Always a war somewhere,** two to four at a time and mostly small, not always yours. Pirates, blockades and border fights never stop. You can stay out, sell to one side, sell to both, or join.
- **Wars have reasons:** a country short of something its neighbour has, a pile of weapons next to someone weak, an old grudge. They end when a side is beaten, runs out or is worn out.
- War uses things up twice: while it is fought, and in rebuilding. Peace must still use up most of what is made.
- **Units,** each with one job: soldiers take and hold land, patrol boats guard fishing boats and cargo ships, warships block ports, landing ships carry an army over sea, tanks break lines, air defence stops jets, drones and missiles, drones are the poor country's jet, missiles hit a port from far away, jets reach anything. Submarines may come later.
- No unit wins alone. Drones empty air defence, tanks and soldiers clear it, and only soldiers can take a country.
- **Jets are the top of everything.** One takes about 100 steel, 80 machines and 150 electronics, and a pilot takes years to train. Few countries sell them, and they sell the spare parts too. Used well, ten jets on the right five targets set a rich country back by years: hit the fuel depot, port, power station, steelworks or electronics works and everything after it stops.
- **One drain rule for everything.** Roads, trucks, factories, ships and jets all wear out, about 8% a year, and are mended with what they are made of. Hard use wears them faster, war about ten times faster. So a country with jets and weak factories is dangerous for a few weeks, and the better industry wins a long war.
- First to build: patrol boats, air defence, jets.

## Taken from StateCraft and Industrialise
Both are read-only reference. We take ideas, lessons and map data, never code.

**From StateCraft**
- The real Earth map, with real mineral sites sized by real reserves (its data came from the US Geological Survey; keep the credits). Oil, gas, coal and uranium shares there are estimates.
- Light for the town: one power line, and the poles go up street by street. Factories get their power first and the people what is left, so it never stops anything. They pay for it, shops stay open longer, houses get bigger and people come faster. A house that got bigger stays that way.
- Roads go where your hand goes. Press at a gate or a road, drag, let go: the road you see while dragging is the road you get, with its length and price beside it. The game never picks another way. What can't be built turns red and says why. A road can cross another, and trucks turn there. "Draw it for me" is offered, never forced. Click any road you built to remove it: all its money comes back and the land lies as before.
- Inventory shows everything the country has and where it is: at the port, with your people, on boats, in factories, on trucks, on its way by ship.
- Factories don't run dry because of the way there: the further the port and the more trains share the line, the more they order at once.
- Trains flow. Shared track has a lane for each direction: trains that meet pass side by side, and one follows another with a gap. They never drive through each other.
- Trains: you draw the track yourself, like a road: press, drag, let go. It goes wherever a road can go, hills too: the ground under it is made smooth, and trees make way. It bends in round curves and leaves other track like a switch, however shaky your hand was. If it ends just before a gate, the building says how many metres are missing. It runs between gates, other track and the port, for $120 a metre. A factory whose track reaches the port gets its own train, which carries as much as 50 trucks and takes over their work: ore and fuel out, steel and cans back. Click a piece of track to remove it and get your money back. What the train had on board goes back to its factory, and the trucks return if there is a road. Several factories can share track: only one train at a time is on the shared part, the others wait before the join, and trucks wait at the crossing. A factory with track has room for four times the supplies, so trains leave full instead of often. An old line with a station keeps working. The idea is old here: Zanzibar really had a railway, the Bububu line.
- Cement: the island is limestone, so a cement works needs no ship to feed it, only power and fuel. Your town takes cement first: every 60 cement turns an old house into an apartment block, as long as there is work for the people who move in. Ships buy the rest. So factories make jobs, and jobs make the town tall.
- Schools: a school stands in town, needs no trucks and no power, only teachers, and has room for 6,000 people. Your country learns slowly and forgets slower. When everyone went to school, every factory makes half as much again. If the teachers aren't paid, nobody learns.
- Machine works: once 3 in 10 people went to school you can build one. It turns two parts of steel and one of copper into machines, uses your own steel first and buys what is missing. A machine sells for several times what its steel would.
- Ammo factory: once 2 in 10 people went to school. One steel and one copper make two ammunition. What your army needs for a whole fight stays at your port, the rest sells by itself, and countries at war ask for it. Ammunition you bought yourself is never sold without you.
- Trade: one page for every country. What it buys flows in from the left, through its flag, and what it sells flows out to the right. A wide stream is a lot of money. Every dollar that crosses the sea stands in the books, and a test adds them up. Goods are shown as themselves (small 3D models) and countries by their flags, on every page: words only where a picture can't say it.
- Rankings: money, exports, people, power, army, industry. This is how you see yourself climb to number one. One big table of all 48 countries: click a column to sort, your row never leaves the screen, and whoever you point at is compared with you.
- Steel is stored power: upgrades cost steel, and tearing a building down gives 80% back. What you build in peace is what you can turn into guns.
- War for a province is a race to a score, decided by force, equipment and supply, not luck. Ammunition, food and fuel really get used. Losing your capital hurts most; your last province gets one last stand.
- Rivals have styles you can learn, show their build-up, warn before they invade and need a reason. Selling weapons to someone else's war is a good way to get rich.
- Loans, bonds and going broke.

**From Industrialise**
- Its opening: a factory, its power, a road, and the first sale inside a minute. And its Build buttons, sorted into Industry, Energy, Logistics and Cities.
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
- No invented buyers, no fixed shares of the economy, no money from nowhere: only the national bank makes new money, by its rule, and every shilling of it is counted.

**Left out for now:** currencies, investment funds, share prices, most of the policy sliders.

## Prices and demand
In StateCraft prices kept crashing, jumping and crashing again, and never rose slowly the way real ones do. Its own review of 12 November 2026 measured why: over five years 49 of 112 goods sat at their lowest allowed price every single day, about half of all factory levels had no buyers, and for most of the game the amount of money never changed.

**Prices**
- A price has a home: what the thing costs to make (materials, wages) plus a margin. StateCraft's had none: it moved as long as orders and offers differed, up to 3% a day, until it hit a limit.
- **No limits on prices:** no lowest or highest price, no most it can move in a day. What keeps them calm is what real sellers do.
- Nobody sells cheap what they can keep. With too much on the shelf an owner weighs a lower price now against the cost of storing it until it sells, so the price dips and does not collapse. Raw fish and bread cannot wait: they go cheap or rot.
- Shelves that run empty push the price up, a lot when nearly nothing is left.
- A price never moves without a reason that the game can show in one line: "Fuel is up 30%: the depot was bombed."
- A maker prices from what restocking costs today, not from what it paid months ago. With old costs, a jump in ore made every steel and car maker sell at a loss and stop, and 1 world in 20 fell apart. (This replaces an earlier rule of ours that said the opposite.)
- A shop that charges far more than its goods cost to bring in gets undercut: others ship more in. Without this, fuel that cost 0.4 sold for 5 for ten years while fuel plants stood idle.
- A seller with more orders than it can fill raises its price, even when its shelf looks full. So the country that has the oil gets the money, not the shop abroad.

**Making and building**
- A factory makes what sells and refills its shelves slowly, not flat out and then nothing.
- Owners look at a whole year of sales, so one bad month does not make a mine close.
- Nobody builds because today's price is high. They build because a year of sales shows a need, after counting what is already being built.
- An order counts once. Something you could not buy is not ordered again the next day: that killed the test economy, and in StateCraft it locked up whole household budgets.
- Running factories get materials first, then people, then building sites. Nobody starts a site while its materials are short, except to make more of the very thing that is short.
- Repairs come with the running factories, before new building, except for a factory nobody needs. At the back of the queue everything rots at once.
- The better a factory pays, the more get built, little by little. A sudden yes or no makes everyone build together and stop together.
- A country buys abroad for its own use, and changes supplier slowly, over about half a year.
- A country short of workers buys abroad what it cannot make. Fresh fish and bread cannot come by ship, so they get workers first. Workers must not all run to the best-paid job: in the test nobody was left to farm.
- When something in the ground pays well, people look for more of it, and mines and farms slowly give more. With a fixed amount, one world's copper ran out and cost 23 times as much.
- An army shares with the building sites and does not take everything first. In the test, armies that did left nothing to build steelworks with, and a third of all jobs went.

**Money**
- The national bank adds money as the country makes more, aiming for prices about 2.5% higher each year. Wages rise a bit faster than prices, so people slowly buy more. With a fixed amount of money prices must fall as the country grows (2.7% a year in the test), which is what StateCraft did.

**Demand**
- A good gets into the game only with a use that never ends: it is eaten, burned, or worn out. Being needed once, to build something, is not enough.
- It also needs a second kind of buyer (people, factories, building and repairs, the state, abroad), so that losing one does not kill it.
- Everything built wears out and needs repairs, about 8% a year. That keeps cement, steel and machines selling when nobody is building.
- Demand grows: more people, and richer people who want better things.
- Every good has a line that says who uses it, and what you see when it runs out. If that line is hard to write, the good stays out.

**The world gets on fine without the player.** Left alone it has work, food and slow growth, and Zanzibar is the poorest place in it. Three things about the world make that true, and the real map needs all three:
- **No raw material sits in only two or three countries.** At least half of them have some of each. With two oil countries, those run out of workers while the rest sit without jobs.
- **It starts in balance:** full shelves, enough factories with room to grow, and peace for the first years. Otherwise everyone builds at once, prices jump four or five times and the poor never recover.
- **People without work move** to countries that need them, about 5% of them a year at most.

**The 15 items, measured** in a pretend world (`tools/world.c`: ten countries that trade, a war nearly always on after year four, 22 years counted, 100 random worlds that the settings were not chosen on, 24 December 2026; the right column is 24 of the same worlds):

| | Our rules, no price limits | The same world, with StateCraft's price rule |
|---|---|---|
| Biggest move in a month | 2% (fuel, clothes, canned fish) to 16% (iron ore) | mostly 90% to 194% |
| People with work | 92% | 31% |
| Days a country is short of food | 0.6% (1 in 20: over 1.7%, the worst 2.6%) | 74% |
| Prices per year | +2.5% | +1.2% |

- Lose 40% of all wheat, fuel or steel for a year: the price goes up by 1.6 to 1.8 times and hungry days do not change. Lose 70%: 2 to 3.3 times, and hungry days reach 4% for fuel. Wheat and fuel are back within 5% two years later; steel takes longer. Two wars at once change little. With no trade at all everything stops, because no country has every raw material.
- **More countries work too,** and are steadier: the worst of 12 worlds with 20 countries had 0.8% hungry days, and of 8 worlds with 34 countries 0.6%. A day takes under 1 ms with 20 and about 2 ms with 34, in this rough code.
- **Known hole:** if every fuel plant on Earth stops for a year, two thirds of days are hungry and prices can run away. The real game must handle a good that cannot be had at all: buyers give up and go without.
- **All 15 items stay.** Each sells steadily and factories stand about 16 to 23% idle, which is the spare room they are meant to keep. Weakest: ammunition (three quarters goes to the state, so it lives off war and exports), then copper and iron ore (only factories buy them at home, and iron ore swings the most).
- **Zanzibar's way up:** it lives off clothes, canned fish and cement, then machines and steel, and spends 4 of every 10 import coins on fuel. With nobody playing, it grows faster than the others (5% against 3.3% a year) and is still the poorest of ten after 22 years. That gap is the game.
- Not in the test: separate towns, trucks on roads, blockades of one island, jets and ships as things of their own, and a player doing strange things.

**The first, smaller test** (`tools/market.c`: seven goods, 20 years, 600 random worlds that the settings were not chosen on, with bombed fuel, a bad fishing year and a war):

| | New rules | The same, with StateCraft's price rule |
|---|---|---|
| Times a price turned round after moving 25% or more, per good in ten years | about 1 | 73 |
| Biggest move in a month | 18% | 145% |
| Prices per year | +2.5% | +10.6% |
| Factory capacity standing idle | 9% | 73% |
| People with work | 91% | 19% |

Fuel rose by a third when 40% of its supply was bombed, and was back to normal two years later. Not in the test: trade between countries, separate towns, transport, and a player doing strange things. The real one gets the same checks in `make test`: these numbers are the limit.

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
One thing at a time; nothing new until the last thing is solid: camera from above (done), then the Zanzibar island (done: 1 metre in the game is 22 real ones, and Stone Town is drawn bigger than its share so you can walk it), then the simulation speed test (done), then fishing boats, a fishery and roads, lorries and money (done: the first 20 minutes, below), then the world map, trade and rankings (done), then a warehouse that fed villages (done, and taken out again: having to travel to other places and feed them was a chore), then orders from abroad and the first steel (being tried: the fish loop alone was boring, so orders came in), then an opening like Industrialise's (being tried: factory, power, line, road, first sale within a minute, and Build sorted into drawers; if it is not fun, change it before anything else is added), then one growing town and a free choice between fish and wheat (done), then a Build menu that grows (done; an industrial zone came with it and was taken out again: schools decide what you can build), then a power line to the town, then trains (a railway costs about twice what a road does and carries several times as much; a train leaves only with a real load; it pays once trucks can't keep up, so not before there is a steel mill or several factories), then a war that cuts your ore in the middle of an order, then choosing who to arm, then a jet, bombs and one enemy. The wheat farm is built (the player looked for one and did not find it); a bakery and schools come when an order makes you need them. Start with the six items of the first step. Prices must settle in a long automatic test before more are added.

## The first 20 minutes
Your country starts as the poorest on Earth: a bare island with dirt tracks, one shed, a wooden derrick, $66,000, 110 wheat and 7,330 people. Its one fishing boat is just coming in, 50 fish lie on the quay and a ship waits to buy. No factory, no electricity, no crane, no cars: you build those. `src/play.c` holds the rules and `src/play.h` every price.

- **One goal at a time.** The game always says one thing to do next, why, and what it costs, and one click does it: start with fish or wheat, give it power, connect the line, link it to the port. After the first sale: the other one of the two, a second boat, a bigger fishery, a crane. Buttons you can't use yet stay away. `play_aim` picks the goal. When there is nothing to do but wait, the goal says so, and what the boat or the ship is doing.
- **The first sale within a minute.** The opening is Industrialise's, on our island: something is already moving, you add the missing piece, and it pays. In every world tried the first cans are sold about 60 seconds after a sensible player starts.
- **Power.** A factory needs electricity. A generator costs $9,000 and burns fuel every hour; a solar field costs $20,000, runs free, and gives a quarter in a storm. Either makes 100 kilowatts. A fishery takes 60, a bigger one 160, a steel mill 100, a farm 10. One click on a line's sign hangs it between two places, at $12 a metre, and everything on the same lines shares what there is. Too little, and all of it slows down together. With none, a factory stops, while a farm goes on by hand at about a third of the speed. A factory with nothing to do burns only a fifth.
- **Build is sorted by what a thing is for:** Industry (what makes things), Energy (what powers them), Logistics (what moves them). The drawer that holds what you need next has a red dot and opens first. A Cities drawer comes when there is something real to put in it. Before you click you see the building standing there, what its road will cost, and in red why it can't stand there.
- **Build starts small and grows with you.** At first there is a fishery, a wheat farm, power and a road. The boat, the bigger fishery, the crane, the steel mill and the machine works turn up one by one, each when you have a use for it, with a line of news and a red dot. What once showed never goes away. The rule is `play_opens`.
- **Harder industry waits behind the schools.** A cement works needs 5 in 100 people who went to school, a steel mill 10, an ammo factory 20, a machine works 30, and one day a jet about 90. Until then its card stands dimmed in Build and says how far you are. People learn slowly, and the last ones slowest: with room for everyone, 1 in 10 after ten days, 3 in 10 after six weeks, half after four months, 9 in 10 after ten years. One school takes nobody past half the world in a week. There is no industrial zone any more: factories stand wherever there is room, as many as you can pay for and find workers for. A game that has a zone keeps it. What holds you back is schools, power, workers (one in eight people), the crane and the trucks.
- **What a building costs follows what it earns.** A steel mill costs $120,000 and a machine works $160,000, so each pays for itself in about three weeks in a country that does well, and more slowly where the prices are low.
- **Click the port** and it says how much it can lift in a day, how much it really lifted, what waits on the quay and for whom, and the one thing that would help: a crane, a railway, or nothing at all.
- **Items, never weights.** The player reads 26 fish or 15 wheat, and a price for each. Inside, one item is 100 kilos (`ITEM` in `src/pen.h`); no sign or page ever shows a kilo or a tonne.
- **Nothing of yours rots.** Fish, bread and cans wait until somebody eats, uses or buys them. What you buy abroad stays yours: the ship never sells it on by itself, and your people eat it before anything new is bought.
- **Wars eat.** A country at war wants three times as much food, fuel, steel and machines and pays a fifth more. What you sell it goes to its army, so your cans can decide a war. A soldier eats on top of what the people eat: the more people and the bigger the army, the more cans and bread, and an army that gets none loses 0.4% of its strength a day.
- **Everyone in the world eats.** Food is counted by head: a country with twice the people wants twice the cans and bread. Raw fish is bought only by countries with fisheries.
- **War is where the money is, and the danger.** A country at war borrows, works longer hours and buys more of everything, so food and steel get dearer there. When a war begins, both sides ask you at once, for bigger orders at better pay. Take one and you have picked a side: the other stops trading with you and sinks one in five of your ships until it is over. If your side wins, it pays you a quarter of what you delivered on top. A war can also catch a ship that is on its way to you from there. One offer on the table always comes from a country at peace, so you can stay out of it.
- **Every dollar has a name.** The Treasury page shows the money day by day and what it came from and went to. Its sums always match the treasury to the cent.
- **Factories buy what they need.** A mill orders its ore and fuel, a machine works its steel and copper, and a big fishery the fish your boats don't bring, as long as there is something to earn. A small fishery lives from your boats. With a crane, cans go out in whole containers.
- **Big plans, paid at once.** Every building, and your fishing boats, goes up to level 10. Pick how many levels, pay for all of them, and they are built one after the other while it keeps working. Bigger boats look bigger, sail with more fish and fill your fisheries.
- **Danger is counted.** While a country hunts your ships, what your factories buy by themselves counts the ships that sink, and no single ship carries more than a tenth of your money.
- **Every factory shows its work.** Its sign says how much it makes a day. Click it: what goes in, what comes out, how busy it is, what it earns, and the one thing that slows it down. Click the port: what goes out and what comes in, how many and for how much. These are counted, never guessed.
- **You see it travel.** A full truck looks full, in the colour of its load. Click a factory and every truck of it shows what it carries, and the box says how much is at sea, at the port, on trucks and inside. Trucks hired for ore start at the port.
- **It tells you what holds you back.** One notice on the left: the building that costs you the most by not running, why, and what you miss a day. It never counts what is already on its way, a click takes you there, and it goes when that is solved.
- **Prices like a market.** A change is a percentage, green or red. After a start from almost nothing it is a sum.
- **The round.** The boat finds fish and brings it to the quay, trucks take it to the fishery on the road you drew and bring cans back. The people eat first: 3.4 days of cans always stay at the port for the town (a boat is away for two, and a storm can add one), and only what is over goes abroad by itself. An order you took can use them all. Without a fishery the town lives on bread. The list on the left, “How you make money”, shows these steps in order; the red one holds up the others. The derrick, later the crane, loads the ship, and the ship pays. A day lasts 30 seconds; you can stop the days or make them go 2 or 4 times faster.
- **Fish or wheat.** You are never made to start with fish. When a game opens, two red signs stand in the picture: a fishery for $30,000 (cans, once it has power) and a wheat farm for $15,000 (bread, and wheat to sell). Fish earns more in the end; wheat is cheaper and works without power from the first day. Build the other one whenever you like. `lay_farmland` looks for fields: one more field is worth 80 m of road, and the town leaves the land behind the port free for them.
- **One town.** The island is plain: no villages, nowhere to travel to, everything is built in one place. Your town starts with 7,330 people. New houses, for 40 people each, go up one by one along straight streets behind the old stone town, as long as there is work and nobody is hungry; every job brings about 25 people. No work or no food: nobody comes, and the sign over the town says why. The main street stays free, because every other street hangs on it. There is room for more than 150 houses in every world (`src/grow.c`). A game saved in the time of the warehouse gets its price back.
- **Every fish, can, grain and coin is in one place.** People pay you for fish and bread out of the wages they earned; ships pay from abroad; the country itself costs $2,060 a day. The test counts everything each minute.
- **Prices are never held.** Fish gets cheap when it piles up and dear when the shelves are empty. Shopkeepers go by the last two weeks, so one boat is no crash. In the test it stays between 45 and 77 cents, and moves at most 4% in a day.
- **You can always find your boats.** Each has a sign saying what it is doing and how much fish it carries. Click it, or “Boats catch fish” in the list, and the camera sails along until you move away. Every other step in the list takes you to its place too.
- **Orders.** The world wants things, and you race to deliver them. Three offers lie on the table: a country, a good, a pay, a deadline. Two fifths of the pay come when you say yes, the rest with every box that goes on board, and the ship waits up to two days for what is still being made or driven. You run up to four at once. For each you choose who sells you what it takes: the fastest, the cheapest, or a country at war, which is cheap but loses one ship in three. For steel you also choose: buy it ready-made and earn little, or build a mill, bring ore and fuel in, and earn more. You may ask for more once: two in three pay a fifth more, the others walk away. Too late, and you give the money back and 15% on top, and another country gets the deal. Orders grow as you deliver.
- **Orders come to you.** When nothing runs, no road is missing and you have done nothing for a few seconds, the page with orders opens by itself. Say no, and it stays away for six days.
- **Your own wheat.** A farm costs $15,000 and grows 40 wheat a day on the fields round it. It fills the wheat you promised, then your people's bread, and the rest waits on the quay for the next order. The wheat you grow costs nothing abroad, so a wheat order is nearly all profit. One farm is enough: land is scarce.
- **Never a dull half minute.** When there is really nothing to do, one click skips ahead, and time slows down by itself as soon as something needs you or goes wrong. Every choice has at least two good answers, and you can lose something.
- **Factories shop for themselves.** Every steel mill and machine works buys the ore, fuel and steel it needs, and the game says what it bought and for how much. It always leaves some money in the treasury.
- **Selling: one page.** Along the top stands everything you have, with how much; a click on a good shows only that one. "All orders" shows the countries that ask for something big: more money, but with a day to keep. Whatever is left over sells by itself, so the page is never a chore. A good you don't have says which building makes it. What you took and what you sell stand together at the bottom. Every good has buyers and sellers from 47 countries, each with their own price. You sell at the best price with one click, as often as you like, or set your own and wait. Selling a lot pushes your own price down for a while: that is what stops you from winning with fish alone.
- **The port grows too.** Its crane never swings back empty: after a box comes in, a box goes out. Once there is a crane the port has ten levels like every building, and each lifts more at once. It is the ceiling on all trade, so it has to grow with the factories.
- **Every building has levels.** Click it: the panel says what the next level brings and costs. Ten levels, each much dearer than the last, and each adds more than the one before. Power and workers grow slower than what it makes, so a big factory makes far more with each worker: that is how rich countries got rich, and how you catch up.
- **You start as a village.** Under a thousand people. The town is there because you built it.
- **What runs itself is never a button.** Trucks come when a full load waits and nobody is free to fetch it; you pay their drivers and fuel. Wheat comes by ship before the bread runs out, paid as the bread is sold, unless your farm grows enough. Build holds only what you build. More boats help only if the fishery has room; fish too much in one place and the boats come home half empty. Storms keep boats in the harbour, and shops abroad pay more or less when other countries sell less or more.
- **Neglect costs.** With nobody in charge the people live on bread alone, the treasury runs down and Zanzibar stays last. Run out of money and the fishery stops.
- **Measured with a pretend player** (`src/pilot.c`): the first pay comes after about a minute, and in ten minutes the town grows from 7,330 people to about 12,000, whether you start with fish or with wheat. In 36 games of ten minutes, with quick and slow players on fuel and on the sun, they delivered 12 orders, missed 1 or 2, and GDP per person went from $340 to about $1,280. Doing nothing sells nothing and earns nothing.
- **GDP per person is the score**, always in the corner: what everyone makes in a year, divided by the people. Cloves, visitors, small boats and public services give $300. Fish you land and cans you make come on top, less what went into them. It decides your place in the world. The richest countries start near $80,000, and fish alone, with every boat you can own, stops near $1,800: 44th of 48. Only industry takes you further.
- **Every road leads to the port.** A test walks them all, because a road that joins a cut-off street gets no lorry.
- **Made for the touchpad.** Press and drag moves the land, also when the press starts on a sign. With Control held it turns and tilts around the spot you pressed, and glides a little when you let go, as in Google Maps. Two fingers move it too, pinch zooms where you point, double-tap jumps in and out. A small compass shows once north is no longer up, and a click on it turns you back. Twist, and Option and swipe, turn it too. On the Earth a press spins the globe and Control turns it. A mouse works as well, but nothing may need one.
- **War comes to your land.** Sell to a country at war and its enemy becomes yours; the game says so and asks twice. A rich country with an enemy and a weak army gets visitors: a fleet sails for two days, lies off the beach for three, then lands in the north or the south. Each side has one number, its strength: a soldier is 1, a big gun is 50. The stronger side wins, always. You see both numbers, how much you are short, and one button buys what is missing for the least money. Soldiers run from the town to the beach, fight, fall and are replaced, and the line moves only as far as they get. More can be sent in the middle of a fight and turn it. Lose, and the buildings on that land stand still until you take it back, which is the same fight started from the edge and only allowed when you are the stronger one. Nobody takes money from anybody: war costs what you choose to spend on it. The town with the port can't be taken, so you are never stuck.
- **The war map.** Your land is green, theirs is red, each with its country's name written over it and a white front line between them that moves with the fight. Soldiers, guns, ships and the land itself can all be clicked, with or without the map: a box says what it is, how it is doing and what you can do about it. Only the ground is coloured, so buildings and soldiers stand out.
- **Bombers.** During a war their planes come over your island about every two days. A day before, a sign stands over the place they fly to: a building, a power plant, the port or the track. What they hit stands still until your people have mended it, with steel, cement and machines that are bought by themselves. A bombed port loads three times slower, and trains wait in front of broken track. You choose what gets mended first. Without money it takes twice as long.
- **A cool Mac.** Drawing the island is nearly all of the heat. While you look around it is drawn 60 times a second, while the camera stands still 30, behind a page 15, while paused 4. Menus and pointer always keep 60. While you are in another app: 20 for everything.
- **The market is as deep as the world.** Each country offers 6% of what it really makes or uses in a day, so buying or selling a thousand items hardly moves a price. Only an order that is large next to the whole world moves it, by 15% at most, and most of that is gone a day later.
- **Everything is an item.** Nothing you need is hidden in a price. Ammunition is bought (World, War, or Buy & sell), lies at your port, shows in the Inventory next to your soldiers and guns, and every hour of fighting uses some up. Your own rifle loads from the same stock. An army without any fights with about a third of its strength. Winning all the land takes about 125 hours of it, holding a beach about half.
- **Going down into a fight arms you.** Tab, or a click when you are already on foot, puts you at the front with your rifle.
- **Anti-air guns.** Each stops one bomber, wherever it flies, and there is nothing to place or move. Every plane you shoot down is gone for the rest of the war, so enough guns end the raids. The end of the war turns the planes round.
- **Your own orders can't drain you unseen.** When goods you keep buying lie unused and what is still on order costs more than twice your treasury, a notice says so and leads to the orders.
- **Click it on the map.** The way to do nearly everything: click the thing itself, and a box shows all there is to know about it and all you can do with it. Pages are for what has no place on the island. Every new thing gets its box first.
- **The military base.** One building ($60,000) where your army lives: soldiers in rows on its parade ground, big guns beside it, anti-air guns in the open land round it, no longer spread over town and port. Its box runs the army: strength against theirs, soldiers, guns and ammunition to buy, the war room and the war map. Your soldiers and guns open the same box. Without a base they camp by the town.
- **Any building can move.** Its box has Move: the building follows the pointer, green where it fits, and a click puts it there for a tenth of its price. All that lies in it and its trucks go along; roads and track stay where they are, so it needs a new link.
- **Trains never wait for a free track.** At the port each train has its own place in the train shed, and trains pass side by side. A train takes everything that is there for its factory, so a big order is a few full trips and not many small ones.
- **The town never hits a ceiling.** When every plot is taken, houses become apartment blocks, and blocks become towers. Past the first 140 it only grows while your buildings lack workers, so it never makes you poorer for nothing. A sign that says what is wrong also says what helps, and only what can really be done.
- **A train feeds the hungriest first.** When two factories need the same goods, the one that would run dry first gets them.
- **A yard holds ten days** of what its factory makes. A factory stops because it is full only when nothing has been fetched for that long.
- **Not there yet:** your own bombers, electronics and cars, jobs that change with what you build, and people walking to work.

## Built so AI can debug it
Everything must be checkable without a person: runs without a window, takes its own pictures, replays a real session exactly, swaps code while running. Every new system gets the same, plus a test that nothing is created or lost.
