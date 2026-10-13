# Audio Shader Visualizer

A GPU-driven audio visualizer. The smoothed spectrum summary (bass / mid /
treble / level) from `ScreenPlaySysInfo.AudioVisualizer` is fed as uniforms into a
compiled fragment shader that draws a ring whose outline waves with the
spectrum. `time`
advances once per frame through `FrameAnimation`, so it stays smooth at
wallpaper resolution.

## Files

- `audiovisualizer.frag` — GLSL source (Qt 6 RHI, `#version 440`).
- `audiovisualizer.frag.qsb` — precompiled shader loaded at runtime.

If you edit the `.frag`, recompile with the `qsb` tool that ships with Qt:

```
qsb --glsl "100es,120,150" --hlsl 50 --msl 12 -o audiovisualizer.frag.qsb audiovisualizer.frag
```
