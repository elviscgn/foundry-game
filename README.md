<p align="center"><img src="docs/banner.jpg" alt="Foundry: take the poorest country on Earth to number 1" width="100%"></p>

You run **Zanzibar**, the poorest of 48 countries. You have $66,000, one fishing boat and a village of 200 people to feed. Start with fish or with wheat: build a fishery or a farm, link it to the port, and sell what your people don't eat. With work and food the village grows into a city, house by house. Then sell to the world, and climb the ranking one country at a time.

The other 47 don't wait for you. They trade, get rich, go broke and fight wars over what's in the ground.

## How you make money

<img src="docs/money.svg" alt="Boats catch fish, your people eat first, the fishery cans the rest, trucks carry the cans to the port, and ships buy them" width="100%">

You build it, and it runs itself. If something is holding you up, that step turns red and says why.

<img src="docs/trade.gif" alt="The port at work: trucks carry cans while a ship comes in" width="100%">

## Zoom out from your port to the whole Earth

<img src="docs/earth.gif" alt="Zooming out from the port of Zanzibar until the whole Earth is in view" width="100%">

It's one map. No loading, no separate world screen.

| Countries | Minerals |
|---|---|
| <img src="docs/countries.jpg" alt="The Earth coloured by country"> | <img src="docs/minerals.jpg" alt="Iron, copper and fuel as crystals on a dark Earth"> |
| **Blueprint** | **Flat map** |
| <img src="docs/blueprint.jpg" alt="The Earth drawn as a blueprint"> | <img src="docs/flat.jpg" alt="The whole world as a flat map"> |

## Build a railway

<img src="docs/train.jpg" alt="A steam train with five wagons on its way from the port to the steel mills" width="100%">

Pick a spot next to your factories and the track finds its own way to the port. One train carries as much as 50 trucks.

## Watch the town grow tall

<img src="docs/town.jpg" alt="Zanzibar Town on day 31, with apartment blocks behind the old stone houses" width="100%">

The island is limestone, so you can make your own cement. Your town takes it first and swaps old houses for apartment blocks as long as there is work. Ships buy the rest.

<img src="docs/school.jpg" alt="A whitewashed school with a clock and a football pitch in Zanzibar Town" width="100%">

Then send people to school. The more of them have been, the more every factory makes, and soon you can build a machine works that turns your steel into machines worth several times as much.

## Sell on a real market

<img src="docs/market.jpg" alt="The market: pick a good, see its price, and sell it with one click" width="100%">

47 countries bid for what you make and offer what you need, each at their own price. Sell at the best price with one click, or name your own and wait. Flood the market with canned fish and the price drops, so sooner or later you have to make something harder. Your factories buy their own ore and fuel.

Click any building to upgrade it. There are ten levels, each dearer than the last.

## See who buys what

<img src="docs/books.jpg" alt="The trade page: imports flow in from the left, exports flow out to the right, and all 48 flags" width="100%">

What you buy flows in, what you sell flows out. Every one of the 48 countries has the same page: click a flag.

## Climb from 48th

<img src="docs/ranking.jpg" alt="The ranking of all 48 countries, with a graph" width="100%">

Compare all 48 by GDP per person, GDP, people, skills, exports or army.

## Play it

For now, Foundry is only supported on Mac (Apple silicon). Install Xcode's command line tools first, then:

```sh
git clone https://github.com/elviscgn/foundry-game.git
cd foundry-game
make app
```

That puts **Foundry** in the Applications folder of your home folder. Click it like any other app. To start it from the terminal instead, use `./play`.

| Touchpad and keys | |
|---|---|
| Press and drag, two fingers, or <kbd>W</kbd> <kbd>A</kbd> <kbd>S</kbd> <kbd>D</kbd> | Move (<kbd>Shift</kbd> is faster) |
| Pinch | Zoom, all the way out to the Earth |
| Hold <kbd>Ctrl</kbd>, press and drag, or <kbd>Q</kbd> <kbd>E</kbd> | Turn and tilt |
| <kbd>Option</kbd> and two fingers | Tilt |
| <kbd>B</kbd> | Build |
| <kbd>R</kbd> | Ranking |
| <kbd>M</kbd> | Earth, and back home |
| <kbd>P</kbd> and <kbd>F</kbd> | Pause, and make the days go faster |
| <kbd>Tab</kbd> | Drop down and walk around your island |
| <kbd>Esc</kbd> | Menu |

<details><summary><b>All the controls</b></summary>

**From above**

| Do | Does |
|---|---|
| Press and drag, swipe with two fingers, or WASD | Move over the island (Shift is faster) |
| Pinch | Zoom towards the cursor. All the way out is the Earth |
| Double-tap with two fingers | Jump in close, and back out |
| Hold Ctrl, press and drag, or Q and E | Turn around the spot you pressed, and tilt |
| Click the compass | Face north |
| With a mouse: wheel, right-drag | Zoom, move |
| Tab | Drop in where the cursor points, and back up again |
| M | The Earth: 1 Earth, 2 Countries, 3 Minerals, 4 Blueprint, 5 Flat map. M again goes home |
| B | Build: fisheries, a wheat farm, a steel mill, an industrial zone, power, roads, boats, a crane, a railway, a cement works, schools, a machine works. New things turn up as you grow (Zanzibar) |
| O | The market, and big orders from other countries (Zanzibar) |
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

</details>

## Under the hood

Written from scratch in C, with Metal for the graphics and no game engine. The code reloads while you play, and the same game played twice gives exactly the same result.

- [How to work on it](docs/DEVELOPING.md)
- [How the game is meant to work](DESIGN.md)
- [Where the map data comes from](docs/CREDITS.md)
