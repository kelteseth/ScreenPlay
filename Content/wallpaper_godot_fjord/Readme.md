# Fjord Cave

A warm campfire in a cave high up in the head wall of a fjord. You look down
about 220 m onto a misty sea, with a red sunset on the right and an aurora
above. The wind blows snow past the entrance. By the fire there is a stone seat
with a fur, a stag skull leans against the wall, a rune sword lies frosted on
the floor and a bird nest sits on a ledge. Far below, a broken longship lies
against sharp sea stacks. You hear the fire crackle. Hand-painted look in the
spirit of 2008-era Northrend. Cheap to render: one shadowed light (the fire),
sun shadows baked into the fjord, instanced pines, painted props on flat cards
and decals, and small shaders for the sky, water, mist, terrain and flames.

Fog, mist, sun, sky, aurora, water, fire, snow, wind and the overall look can be
changed in ScreenPlay, the sword turned off or made to glow more, and the fire
made louder or quieter. The options are listed under `properties` in
`project.json`; `wallpaper.gd` applies them. ScreenPlay only sends values the
user changed, so the defaults in `project.json` must match the scene.

The sun shadows on the fjord are baked for three sun heights; the shaders blend
between them, so the sun can only move up and down, not sideways.

## Files

- `wallpaper.tscn`: the scene: camera, sun, fire, water, mist, aurora, pines, blowing snow
- `wallpaper.gd`: applies the settings from `project.json`
- `terrain.gdshader`: painted cliff texture on steep sides, ground texture on flat parts, snow on top, baked sun shadows
- `pine.gdshader`: pines that sway in the wind, dusted with snow
- `sky.gdshader`, `water.gdshader`, `flame.gdshader`: sunset sky, rippling water, fire
- `aurora.gdshader`: aurora curtains on a dome behind the mountains
- `card.gdshader`: the painted skull and nest on flat cards facing the camera
- `mist.gdshader`: drifting mist low over the fjord
- `vignette.gdshader`: darkens the screen edges
- `fire_light.gd`: makes the fire light flicker
- `cave_layers.gd`: keeps the sunset light out of the cave so only the fire lights it
- `pines.gd`: places the pines from `models/pine_*.tres` as GPU instances
- `materials/`: the materials assigned to the imported models (see the `.glb.import` files)

## Rebuilding

The textures and models come from three scripts:

- `paint_textures.py`: paints the rock, ground, snow and fur textures and the
  sword, skull and nest with Nano Banana Pro through [OpenRouter](https://openrouter.ai)
  (needs `OPENROUTER_API_KEY`), makes the textures tile and cuts out the props.
- `gen_textures.py`: the noise, snow flake and frost textures.
- `gen_sounds.py`: synthesizes the fire sound in `sounds/`
  (needs ffmpeg with libvorbis).
- `build_models.py`: makes the cave, the seat, the fjord cliffs, the sea stacks, the wreck and the ice floes,
  bakes the sun shadows, and places the props, the boat and the pines. Run it with Blender on a folder that holds these Quaternius files:
  - Stylized Nature MegaKit (glTF, with its textures): `Pine_2`, `Pine_4`, `Pine_5`,
    `Rock_Medium_1` to `Rock_Medium_3`
  - Survival Pack (FBX): `Bonfire`, `WoodLog`, `Pot`
  - Ship Pack (FBX): `Viking boat`, saved as `VikingBoat.fbx`

```bash
blender -b --factory-startup -P build_models.py -- <asset folder> models
```

## Credits

Pines, rocks, campfire, logs, pot and boat by [Quaternius](https://quaternius.com), CC0.
