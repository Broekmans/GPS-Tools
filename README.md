![GPS Tools](docs/images/banner.jpg)

# GPS Tools

A better GPS for the PC version of GTA VI, as a plugin for the VISE mod loader. It gives you trips with several stops, which the stock game does not have, plus a finder for the nearest shop, auto drive, smoother routes, saved routes, and a route line you can follow on the road itself.

GPS Tools only works on **your own waypoint**. Missions, cutscenes and other scripted events keep the game's own route.

## What it does

### Trips with several stops
![One route past four places, numbered in order](docs/images/stops.jpg)

**The stock game only lets you set one waypoint. GPS Tools lets you plan a whole trip.**

- Click on the map to set your waypoint. Every next click adds a place to your route, up to 8 stops and the end.
- Click a stop to remove it, or use **Clear route** to start over.
- Prefer a normal click to start a new route? Turn on **Hold a key to add a stop**. Then only a click with **T** held adds a stop.
- **Shortest route** puts your stops in the order with the least driving.
- Stops are ticked off as you pass them, also when you reach a later one first.

![Four places clicked on the map, the route grows past each of them](docs/images/stops.gif)

![The same four places: 4.9 km in the order they were added, 3.7 km after Shortest route](docs/images/shortest.jpg)

![One click on Shortest route changes the order of the stops](docs/images/shortest.gif)

### Find the nearest
![The Find tab with 19 kinds of places, and a route on the map](docs/images/finder.jpg)

- The tab **Find** in the map window lists the nearest gun store, gas station, food, garage and more: 20 kinds of places.
- It only knows places **you have already discovered**.
- Click a row to go there, click it again for the next nearest. The **+** makes it the first stop of the route you already have.
- Places added by other mods show up as well.

### Auto drive
![Click Auto drive, close the map, sit back](docs/images/autodrive.jpg)

- Get in a car, set a route, click **Auto drive** in the map window and close the map. The game drives along your route.
- This is the game's own auto drive. The stock game only offers it with the cinematic camera; here it works from the normal one.
- Take over at any moment: steer, hold the brake, pull the handbrake or get out.
- It stops by itself at the end of the route and when a mission or cutscene begins.

### Smoother routes
![The same trip: 7.1 corners on the game's route, 4.0 with GPS Tools](docs/images/compare.jpg)

- Prefers fewer corners and more highway over the quickest route, without big detours.
- Three ready-made styles: **Balanced**, **Fewest corners** and **Mostly highway**. You can also set the numbers yourself.
- Press **F11** to switch between GPS Tools and the game's own route. A small popup compares corners, distance, highway and time.

### Around the police
![The route goes round the red wanted area: 784 m inside it on the game's route, 0 m with GPS Tools](docs/images/wanted.jpg)

When the police lose sight of you, they search in a red circle on the map. After the chase they keep looking for you in a red area for a while. Your route goes round both wherever it can. You can turn this off in the settings: **Avoid red wanted areas**.

### A route window on the map
![The route, saved routes and settings in the map window](docs/images/window.jpg)

- Shows every stop with its name, icon and distance.
- Drag a row to change the order, click it to see the place on the map, or click the X to remove it.
- See how long the whole trip is, in distance and time.
- **Undo** takes back your last change, up to 20 of them.
- Save routes, give them a name of your own with the pen, and load them again later.
- Change almost every setting without leaving the map.
- Move the window by its title and resize it at its corner.

![Dragging The Vault above Bayside Apartment changes the route from 4.9 km to 3.7 km](docs/images/reorder.jpg)

![A stop dragged to another place in the list](docs/images/reorder.gif)

![A saved route loaded with one click](docs/images/saved.gif)

### A line in the colours of your stops
![A route on the map with each part in the colour of its stop](docs/images/map.jpg)

Each part of the route has the colour of the stop or map icon it leads to. You can make the line on the map up to four times as thick, and a dark outline makes it stand out.

### Your route on the road
![A solid green line on the road](docs/images/road.jpg)

Arrows, large arrows, dashes or a solid line lie on the road ahead of you, with a glow in the same colour that you can turn down or off.

![Driving along a green line, then a yellow one for the next stop](docs/images/road.gif)

### Stops on your screen
![The list of stops, the minimap and arrows on the road while driving](docs/images/drive.jpg)

A small list shows where you are going, and markers show where the stops are in the world. The minimap can show all your stops too. Each of these can be turned off.

## What you need
- The PC version of the game, build **1.0.2.1** (launcher version v3.1.0).
- **VISE** (tested with 0.9.8). The popup, the list and the markers on screen also need the script plugin (`vise-luau`) and the `scripts/lib` folder that come with VISE.
- `vise-menu` if you want the settings page in the VISE menu. The settings in the map window work without it.

With another game build the mod checks the game's code first. What it does not recognise stays off.

## Install
1. Close the game.
2. Download `GPS-Tools-1.3.0.zip` from the Releases page.
3. Copy the `plugins` and `scripts` folders from the zip into the launcher's version folder, the one that already has a `plugins` and a `scripts` folder.
4. Start the game, open the map and set a waypoint.

When updating, keep your own `GpsTools.ini` if you want to keep your settings.

## Controls

| Action | Mouse and keyboard | Controller |
|---|---|---|
| Set a waypoint, or add a stop | Click on the map | Press the waypoint button |
| Remove a stop | Click the stop | Press on the stop |
| Start over | **Clear route** in the window on the map | Remove the stops one by one |
| Go to the nearest shop, gas station, ... | **Find** in the window on the map | - |
| Let the car drive | **Auto drive** in the window on the map | - |
| Switch between GPS Tools and the game's route | **F11** | - |

With **Hold a key to add a stop** turned on, a normal click or a short press starts a new route. You add a stop by holding **T** while you click, or by holding the waypoint button.

You can change both keys. The mod refuses keys that the game already uses. The window on the map needs a mouse.

## Settings
Open the map and choose **Settings** in the route window, or go to **Insert > Extensions & Custom Menus > GPS Tools**. Everything is also in `plugins/GpsTools.ini`, with an explanation for each setting. Changes apply without restarting the game.

## Remove
Delete these files:
- `plugins/GpsTools.asi`
- `plugins/GpsTools.ini`
- `plugins/GpsTools-routes.txt`, if you saved routes
- `scripts/gps_tools_ui.luau`

The mod never writes to the game's files or your savegame. Its changes to the game are only in memory and are gone when the game closes.

## Privacy
The mod has no code to connect to the internet. It saves only your settings and the routes you choose to save. While you type a name for a route, it reads your keyboard for that name only, so that the game does not react to the keys.

**Dev mode** is off by default. When you turn it on, the mod also writes what it does to `vise.log`, including the places you click and drive to. That helps with finding a fault, but look through the log before you share it.

## Good to know
- The game only shows a GPS route while you are in a vehicle. On foot you can plan a route on the map, and the line appears once you get in.
- Auto drive does not work in every vehicle. A message tells you when it can't start. Another mod that changes auto drive can get in the way.
- If another mod also draws arrows on the road, GPS Tools leaves its own out. Turn one of the two off.
- A few map icons have no drawing in the map window yet and show as a coloured ring.
- Pins of your stops stay on the map until you remove the route or close the game.

## Building it yourself
`build.sh` runs the tests that need no game and builds `build/GpsTools.asi`. It needs `g++`, Python 3 and `zig`. How everything works is in [docs/TECHNICAL.md](docs/TECHNICAL.md).

## Licence
[MIT](LICENSE): you may use, change and share the code, as long as the licence text stays with it. This covers the mod itself, not the game shown in the screenshots.

---
This is an unofficial fan-made mod. It is not made or supported by Rockstar Games, Take-Two Interactive or the makers of VISE. It contains no game files; the screenshots show the game with the mod.
