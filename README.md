# Action pane

A tile with up to eight buttons. Each one runs a script, a scene or an automation of Home Assistant.

## Set up

1. Add the plugin to a screen in Tessera. The screen builds once.
2. In Layout, place the **Action pane** tile from the library's Plugins group, one or two rows high.
3. In the inspector, open **Button 1** and choose its action. Do the same for as many buttons as you want.

| Setting | What it does |
|---|---|
| Show labels | On: text under the icons. Off: large icons alone. |
| Button color | One of the screen's own colors for all buttons of the tile, or no background. |
| Own labels | One field for buttons 1 to 4, one for 5 to 8, separated by `\|`: `Film \| Dinner \| \| Leave`. An empty place shows the name from Home Assistant, a single `-` the icon alone. |
| Action | The script, scene or automation of a button. Empty: no button, and the others close the gap. |
| Icon | **Automatic** shows the icon the entity has in Home Assistant. Or choose one of 47 from the list. |

**Any other icon:** leave Icon on Automatic and set the icon in Home Assistant (the entity's settings, **Icon**), which
shows them all as pictures. The screen carries more than 360 icons. For one it lacks, add it in Tessera under the
screen's settings, **Icons**, and build. Until then the button shows the usual icon of a script, scene or automation.

## Good to know

- The buttons stand together in the middle, at most four in a row where there is height for a second row.
- Every button keeps 7 mm of touch room. On a 4-inch screen with two columns, eight buttons fit even half a row, as icons.
  When a tile is too small for all of them, the last ones are left out and the screen's log says so.
- Small buttons show the icon alone, and a long name ends in dots: give it a short label of your own.
- A tap runs the action at once and lights the button for a moment. It stays lit while a script or automation runs. Red
  means the screen could not send it; a grey one is unavailable in Home Assistant.
- An automation is triggered, not switched on or off. As with **Run** in Home Assistant, its conditions are skipped.
- The screen must be allowed to perform Home Assistant actions (the ESPHome integration, the screen's **Configure**).
- The page editor in Tessera draws with the built-in icons only. An icon you added to a screen yourself is right on the
  screen, and stands in the editor as the usual icon of a script, scene or automation.

## Tested on

Used on a Guition 4-inch (480 x 480). On the CYD 2.8-inch and the Guition 10.1-inch it was checked in Tessera's preview
bench, not on a real screen.

## Problems

Open an issue in this repository, with your screen model and the plugin's version.
