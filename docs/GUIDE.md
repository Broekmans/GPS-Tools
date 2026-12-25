# GPS Tools: the full guide

Everything the mod does, in detail. For a quick look, see the [main page](../README.md).

GPS Tools only works on **your own waypoint**. Missions, cutscenes and other scripted events keep the game's own route.

## Controls

| Action | Mouse and keyboard | Controller |
|---|---|---|
| Set a waypoint, or add a stop | Click on the map | Press the waypoint button |
| Add a stop where it fits best | Hold the click for half a second | Hold the waypoint button |
| Remove a stop | Click the stop | Press on the stop |
| Start over | **Clear route** in the window on the map | Remove the stops one by one |
| Go to a shop, gas station, ... near you or along your route | **Find** in the window on the map | - |
| Let the car drive | **Auto drive** in the window on the map | - |
| Switch between GPS Tools and the game's route | **F11** | - |

With **Hold a key to add a stop** turned on, a normal click or a short press starts a new route. You add a stop by holding **T** while you click, or by holding the click or the waypoint button on a place.

You can change both keys. The mod refuses keys that the game already uses. The window on the map needs a mouse.

## Trips with several stops
**The stock game only lets you set one waypoint. GPS Tools lets you plan a whole trip.**

- Click on the map to set your waypoint. Every next click adds a place to your route, up to 8 stops and the end.
- **Hold a place on the map** for half a second, with the mouse or a controller, to add it where it costs the least extra driving. Your destination stays the same.
- Click a stop to remove it, or use **Clear route** to start over.
- Prefer a normal click to start a new route? Turn on **Hold a key to add a stop**. Then only a click with **T** held adds a stop.
- **Shortest route** puts your stops in the order with the least driving.
- Stops are ticked off as you pass them, also when you reach a later one first.

## Find the nearest
- The tab **Find** in the map window lists the nearest gun store, gas station, food, garage and more: 20 kinds of places.
- It only knows places **you have already discovered**.
- Click a row to go there, click it again for the next nearest. The **+** makes it the first stop of the route you already have.
- Places added by other mods show up as well.

## Stop along the way
- Have a route already? Choose **Along the route** in the **Find** tab. It shows the closest place of each kind to your route, and how far off it is.
- One click adds it as a stop where it lies on the way. Your destination stays the same.

## Auto drive
- Get in a car, set a route, click **Auto drive** in the map window and close the map. The game drives along your route.
- This is the game's own auto drive. The stock game only offers it with the cinematic camera; here it works from the normal one.
- Take over at any moment: steer, hold the brake, pull the handbrake or get out.
- It stops by itself at the end of the route and when a mission or cutscene begins.

## Smoother routes
- Prefers fewer corners and more highway over the quickest route, without big detours.
- Three ready-made styles: **Balanced**, **Fewest corners** and **Mostly highway**. You can also set the numbers yourself.
- Press **F11** to switch between GPS Tools and the game's own route. A small popup compares corners, distance, highway and time.

## Around the police
When the police lose sight of you, they search in a red circle on the map. After the chase they keep looking for you in a red area for a while. Your route goes round both wherever it can. You can turn this off in the settings: **Avoid red wanted areas**.

## A route window on the map
- Shows every stop with its name, icon and distance.
- Drag a row to change the order, click it to see the place on the map, or click the X to remove it.
- See how long the whole trip is, in distance and time.
- **Undo** takes back your last change, up to 20 of them.
- Save routes, give them a name of your own with the pen, and load them again later.
- Change almost every setting without leaving the map.
- Move the window by its title and resize it at its corner.

## A line in the colours of your stops
Each part of the route has the colour of the stop or map icon it leads to. You can make the line on the map up to four times as thick, and a dark outline makes it stand out.

## Your route on the road
Arrows, large arrows, dashes or a solid line lie on the road ahead of you, with a glow in the same colour that you can turn down or off.

## Stops on your screen
A small list shows where you are going, and markers show where the stops are in the world. The minimap can show all your stops too. Each of these can be turned off.

## Settings
Open the map and choose **Settings** in the route window, or go to **Insert > Extensions & Custom Menus > GPS Tools**. Everything is also in `plugins/GpsTools.ini`, with an explanation for each setting. The page in the VISE menu needs `vise-menu`; the settings on the map work without it. Changes apply without restarting the game.

## Privacy
The mod has no code to connect to the internet. It saves only your settings and the routes you choose to save. While you type a name for a route, it reads your keyboard for that name only, so that the game does not react to the keys.

**Dev mode** is off by default. When you turn it on, the mod also writes what it does to `vise.log`, including the places you click and drive to. That helps with finding a fault, but look through the log before you share it.

## Good to know
- The game only shows a GPS route while you are in a vehicle. On foot you can plan a route on the map, and the line appears once you get in.
- Auto drive does not work in every vehicle. A message tells you when it can't start. Another mod that changes auto drive can get in the way.
- If another mod also draws arrows on the road, GPS Tools leaves its own out. Turn one of the two off.
- A few map icons have no drawing in the map window yet and show as a coloured ring.
- Pins of your stops stay on the map until you remove the route or close the game.
