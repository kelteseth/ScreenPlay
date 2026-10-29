# Aurora

Aurora curtains dance over snowy mountains and a line of pines under a starry
sky with a faint milky way. The curtains work like the aurora in the Fjord Cave
Godot wallpaper, and their colors drift through the ScreenPlay palette, the
same colors as the shine on an active timeline. Turn "Colorful" down to get a
classic green and violet aurora.

## Files

- `main.qml`: stacks the three shaders and passes the settings to them
- `sky.frag`: sky, stars and milky way
- `aurora.frag`: the aurora curtains, drawn at half size and added to the sky
- `land.frag`: three mountain ridges with snow and pines

The colors, brightness, speed and how colorful the aurora is can be changed in
ScreenPlay. They are listed under `properties` in `project.json` and set the
matching properties at the top of `main.qml`.

ScreenPlay compiles the `.frag` files when the wallpaper starts and again
when you save one, so you can edit them while the wallpaper runs.
