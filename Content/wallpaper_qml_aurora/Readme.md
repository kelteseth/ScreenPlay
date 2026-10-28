# Aurora

Green and violet aurora curtains dance over two dark mountain ridges under a
starry sky. The curtains work like the aurora in the Fjord Cave Godot
wallpaper.

## Files

- `main.qml`: runs the shader and passes the settings to it
- `aurora.frag`: draws the sky, stars, aurora and mountains
- `aurora.frag.qsb`: the compiled shader that QML loads

The colors, brightness and speed can be changed in ScreenPlay. They are listed
under `properties` in `project.json` and set the matching properties at the top
of `main.qml`.

If you edit `aurora.frag`, recompile it with the `qsb` tool that ships with Qt:

```
qsb --glsl "100es,120,150" --hlsl 50 --msl 12 -o aurora.frag.qsb aurora.frag
```
