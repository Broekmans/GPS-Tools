![GPS Tools](docs/images/hero.jpg)

**The GPS that GTA VI should have had.** Pick all your stops in one go, always see where you are going, and let the car drive whenever you like. No more opening the map for every stop.

### [Download the latest version](https://github.com/Broekmans/GPS-Tools/releases/latest) · [Install](#install) · [Full guide](docs/GUIDE.md)

> **The big update is here: GPS Tools 1.7.** Routes made for you, round trips, full controller support and a new auto drive. [See everything that is new](https://github.com/Broekmans/GPS-Tools/releases/tag/v1.7.0)
>
> **1.7.1** fixes missing place names with newer VISE versions, dragging the map after using a controller, and a possible crash. [What changed](https://github.com/Broekmans/GPS-Tools/releases/tag/v1.7.1)

## Many stops, one trip
**Not possible in the stock game**, which gives you one waypoint. Here you get up to 8 stops and a destination.

![Four stops on the map with one route past all of them](docs/images/stops.jpg)

## Smoother routes, fewer corners
Fewer corners and more highway than the quickest route, without big detours. Or pick another style: fewest corners, mostly highway or avoid highways.

![The same trip with and without GPS Tools](docs/images/before-after.jpg)

## Auto drive, on and off whenever you like
Press **B** and the car drives your route. Press it again, or just steer, and you have the wheel back. On a controller: press the left stick in and hold **A** (Cross). Flat out, fast or calm: you choose the driving style.

![On the left you drive, on the right the car drives: the list of stops shows the key and buttons to switch](docs/images/autodrive-on-off.jpg)

![Auto drive off and on again while driving](docs/images/start-stop.gif)

## Stay away from the police
Lost them? Your route goes round the red area where they still look for you.

![A route around the red wanted area](docs/images/wanted.jpg)

## Find the nearest
Shops, gas stations, garages and more: 20 kinds of places you have discovered, nearest first.

![The Find window with the nearest places](docs/images/finder.jpg)

## Drag to reorder
Move a stop in the list and the route follows.

![Dragging a stop to another place in the list](docs/images/reorder.gif)

## The shortest route in one click
Your stops go in the order with the least driving.

![One click on Shortest route changes the order of the stops](docs/images/shortest.gif)

## See where you are going
Keep your eyes on the road: the line shows the way, and your next stops are on screen.

![Driving along a green line, then a yellow one for the next stop](docs/images/road.gif)

## Add a stop on the way
**Find** shows the shops and gas stations along your route, and how much extra driving time each one costs. One click adds it.

![Find shows the extra driving time of each stop](docs/images/cost.gif)

## Just for fun: live choices
Turn on **Live choices** under Dev mode, and see what auto drive sees and why it picks a gap.

![Auto drive overtakes trucks on a causeway, a panel shows the lanes and what it decides](docs/images/live.gif)

## And there is more

| | |
|---|---|
| ![Saved routes](docs/images/saved.gif)<br>**Saved routes**: load a whole trip with one click | ![Routes made for you](docs/images/suggested.gif)<br>**Routes made for you**: a robbery run, gym and food, or a surprise |
| ![Round trip](docs/images/roundtrip.gif)<br>**Round trip**: one click and your route brings you back | ![Keyboard or controller](docs/images/controller.gif)<br>**Keyboard or controller**: both do everything, also in the map window |
| ![Your own keys](docs/images/keys.gif)<br>**Your own keys**: change every key and button | ![Short tutorial](docs/images/tutorial.gif)<br>**Short tutorial**: a few steps the first time you open the map |

Plus undo, arrival time and a trip summary, places to avoid, back to your car, and settings for nearly everything, right on the map. All of it is in the [full guide](docs/GUIDE.md).

## Install
You need game build **1.0.2.1** and the **VISE** mod loader (tested with 0.9.8 and 1.2.2), with its script plugin `vise-luau` and the `scripts/lib` folder that come with it.

1. Close the game.
2. [Download the zip](https://github.com/Broekmans/GPS-Tools/releases/latest).
3. Copy its `plugins` and `scripts` folders into the launcher's version folder, the one that already has both.
4. Start the game, get in a vehicle, open the map and click.

**Updating?** Replace `GpsTools.asi` and both `gps_tools_` scripts. Keep your own `GpsTools.ini` to keep your settings.

## Safe to try
- **Never touches your game files or savegame.** Missions keep the game's own route, unless you choose otherwise.
- **No code to connect to the internet.**
- **To remove it,** delete `GpsTools.asi`, `GpsTools.ini` and `GpsTools-routes.txt` from `plugins`, and `gps_tools_ui.luau` and `gps_tools_live.luau` from `scripts`.

## For developers
[How it works](docs/TECHNICAL.md). `build.sh` runs the tests that need no game and builds the plugin; it needs `g++`, Python 3 and `zig`.

[MIT licence](LICENSE) for the mod itself, not for the game shown in the screenshots. Unofficial fan-made mod, not made or supported by Rockstar Games, Take-Two Interactive or the makers of VISE. It contains no game files.
