![GPS Tools](docs/images/hero.jpg)

**The GPS that GTA VI should have had.** Pick all your stops in one go and always see where you are going. No more opening the map for every stop.

### [Download the latest version](https://github.com/Broekmans/GPS-Tools/releases/latest) · [Install](#install) · [Full guide](docs/GUIDE.md)

> **The big update is here: GPS Tools 1.7.** Routes made for you, round trips, full controller support and a new auto drive. [See everything that is new](https://github.com/Broekmans/GPS-Tools/releases/tag/v1.7.0)

## Many stops, one trip
**Not possible in the stock game**, which gives you one waypoint. Here you get up to 8 stops and a destination.

![Three clicks on the map, close it, press B, and the car drives the route](docs/images/trip.gif)

## See where you are going
Keep your eyes on the road: the line shows the way, and your next stops are on screen.

![Driving along a green line, then a yellow one for the next stop](docs/images/road.gif)

![The route as a glowing line on the road at dusk, with the stops on screen](docs/images/glow.gif)

## New in 1.7: routes made for you
Open the map and pick one: a robbery run past the shops around you, a gym and a meal, food and then home, or a surprise. Made from places you have discovered, for where you are now.

![Opening Suggested in the map window and clicking the Robbery run, the route appears with its stops](docs/images/suggested.gif)

![Clicking Round trip, the route comes back to where you started](docs/images/roundtrip.gif)

## Pick your stops with ease
Add a shop on the way, or any place on the map, without planning your trip again. **Find** now shows how much extra driving time each stop costs.

![The Find tab with places along the route, and the extra time each one costs](docs/images/along.jpg)

![One click on Shortest route changes the order of the stops](docs/images/shortest.gif)

![A gun store held on the map becomes a stop on the way, the destination stays the same](docs/images/longpress.jpg)

## And there is more

| | |
|---|---|
| ![Find the nearest](docs/images/finder.jpg)<br>**Find the nearest**: 20 kinds of places you have discovered | ![Saved routes](docs/images/saved.gif)<br>**Saved routes**: load a whole trip with one click |
| ![Drag to reorder](docs/images/reorder.gif)<br>**Drag to reorder**: move a stop, the route follows | ![The same trip with and without GPS Tools](docs/images/before-after.jpg)<br>**Smoother routes**: fewer corners, more highway |
| ![Police](docs/images/wanted.jpg)<br>**Avoids the police**: goes round red wanted areas | ![Auto drive off and on again while driving](docs/images/start-stop.gif)<br>**Auto drive**: start and stop it at any time with **B**, or hold the left stick and press A |
| ![The map window with a controller](docs/images/controller.gif)<br>**Keyboard or controller**: both do everything, also in the map window | ![Changing the auto drive key in the settings](docs/images/keys.gif)<br>**Your own keys**: change every key and button |
| ![The tutorial at the first start](docs/images/tutorial.gif)<br>**Short tutorial**: four steps the first time you open the map | ![Find shows the extra driving time of each stop](docs/images/cost.gif)<br>**What does a stop cost?**: see the extra time before you add it |

**Just for fun:** turn on **Live choices** under Dev mode, and see what auto drive sees and why it picks a gap.

![Auto drive overtakes trucks on a causeway, a panel shows the lanes and what it decides](docs/images/live.gif)

Plus a short tutorial, undo, arrival time, a trip summary, places to avoid, back to your car, and settings for nearly everything, right on the map. All of it is in the [full guide](docs/GUIDE.md).

## Install
You need game build **1.0.2.1** and the **VISE** mod loader (tested with 0.9.8), with its script plugin `vise-luau` and the `scripts/lib` folder that come with it.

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
