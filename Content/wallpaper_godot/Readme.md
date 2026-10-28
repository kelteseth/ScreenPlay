# Godot Hello World

A spinning, hovering cube with a "Hello World" label under a sunset sky. Use it
as a starting point for your own Godot wallpaper: open `project.godot` in Godot
4.7, change the scene and save.

ScreenPlay hands the settings listed under `properties` in `project.json` to
`set_wallpaper_property()` in `wallpaper.gd`, one key at a time and only the
ones the user changed. Keep the `value` fields in `project.json` the same as
the scene, or the wallpaper starts out different from its settings.

## Files

- `wallpaper.tscn`: the scene: sky, sun, cube, label and floating sparks
- `wallpaper.gd`: spins the cube and applies the settings from `project.json`
