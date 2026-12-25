![GPS Tools](docs/images/hero.jpg)

**The GPS that GTA VI should have had.** Plan a trip with several stops, find a shop on the way, follow the line on the road, or sit back and let the car drive.

### [Download the latest version](https://github.com/Broekmans/GPS-Tools/releases/latest) · [Install](#install) · [Full guide](docs/GUIDE.md)

**The stock game gives you one waypoint. Here you get up to 8 stops and a destination.**

![Clicking places on the map, the route grows past each of them](docs/images/stops.gif)

![One click on Shortest route changes the order of the stops](docs/images/shortest.gif)

![Click Auto drive, close the map, sit back](docs/images/autodrive.jpg)

![Driving along a green line, then a yellow one for the next stop](docs/images/road.gif)

![The Find tab with places along the route, and how far each one is from it](docs/images/along.jpg)

![A gun store held on the map becomes a stop on the way, the destination stays the same](docs/images/longpress.jpg)

## And there is more

| | |
|---|---|
| ![Fewer corners](docs/images/compare.jpg)<br>**Smoother routes**: fewer corners, more highway | ![Police](docs/images/wanted.jpg)<br>**Avoids the police**: goes round red wanted areas |
| ![Find the nearest](docs/images/finder.jpg)<br>**Find the nearest**: 20 kinds of places you have discovered | ![Drag to reorder](docs/images/reorder.gif)<br>**Drag to reorder**: move a stop, the route follows |
| ![Saved routes](docs/images/saved.gif)<br>**Saved routes**: load a whole trip with one click | ![Stops on screen](docs/images/drive.jpg)<br>**Stops on your screen**: always know what is next |

Plus undo, trip distance and time, and settings for nearly everything, right on the map. All of it is in the [full guide](docs/GUIDE.md).

## Install
You need game build **1.0.2.1** and the **VISE** mod loader (tested with 0.9.8), with its script plugin `vise-luau` and the `scripts/lib` folder that come with it.

1. Close the game.
2. [Download the zip](https://github.com/Broekmans/GPS-Tools/releases/latest).
3. Copy its `plugins` and `scripts` folders into the launcher's version folder, the one that already has both.
4. Start the game, get in a vehicle, open the map and click.

**Updating?** Keep your own `GpsTools.ini` to keep your settings.

## Safe to try
- **Never touches your game files or savegame.** Missions keep the game's own route.
- **No code to connect to the internet.**
- **To remove it,** delete `GpsTools.asi`, `GpsTools.ini` and `GpsTools-routes.txt` from `plugins`, and `gps_tools_ui.luau` from `scripts`.

## For developers
[How it works](docs/TECHNICAL.md). `build.sh` runs the tests that need no game and builds the plugin; it needs `g++`, Python 3 and `zig`.

[MIT licence](LICENSE) for the mod itself, not for the game shown in the screenshots. Unofficial fan-made mod, not made or supported by Rockstar Games, Take-Two Interactive or the makers of VISE. It contains no game files.
