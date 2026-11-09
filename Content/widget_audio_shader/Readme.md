# Audio Shader Visualizer

A GPU-driven audio visualizer. The smoothed spectrum summary (bass / mid /
treble / level) from `ScreenPlaySysInfo.AudioVisualizer` is fed as uniforms into a
compiled fragment shader that draws a ring whose outline waves with the
spectrum. `time`
advances once per frame through `FrameAnimation`, so it stays smooth at
wallpaper resolution.

## Files

- `audiovisualizer.frag` — GLSL source (Qt 6 RHI, `#version 440`). ScreenPlay
  compiles it when the widget starts and again when you save it.
