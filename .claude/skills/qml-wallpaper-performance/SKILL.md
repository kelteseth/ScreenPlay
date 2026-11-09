---
name: qml-wallpaper-performance
description: 'Keep QML wallpapers and widgets in Content/ cheap on the GPU: find what costs, cap the frame rate in project.json, render soft effects at lower resolution, and update slow elements less often than the screen. Use when writing or changing a QML wallpaper or widget that animates (ShaderEffect, FrameAnimation, particles, Animators), when one is slow or uses a lot of GPU, or when asked about fps, frame rate or GPU load of content.'
---

# QML wallpaper performance

A wallpaper runs all day behind everything else, so its GPU cost matters more
than in an app. Load `qt-qml` for general QML rules; this skill covers what is
specific to always-on content. Every number below was measured on a 3440×1440
screen with the method at the end.

## How the cost works

- **Cost = work per frame × frames per second.** Qt Quick redraws the whole
  window every frame while anything animates: `FrameAnimation`, an
  `Animation`/`Animator`, a `ParticleSystem`, an `AnimatedImage`, a `Timer` that
  changes a binding. Nothing is cached unless you ask for it.
- **The frame rate is the first lever.** Aurora used 19 % GPU uncapped and 9 %
  at 30 FPS.
- **Measure before you optimise.** One element is usually almost all of the
  cost. In Aurora the half-size aurora shader was 8.3 %; the full-screen sky and
  mountain shaders together were 0.4 %. Caching the sky and mountains, the
  obvious guess, saved nothing.

## 1. Cap the frame rate in project.json

```json
"fpsLimit": 30
```

It says "this content never needs more than 30 FPS". The effective limit is
`Util::effectiveFpsLimit()`:

1. the user's per-wallpaper FPS choice, if they made one, else
2. the global FPS setting, capped by `fpsLimit` from `project.json`.

A lower global setting (for battery) still wins, and the user can raise the
limit per wallpaper. The startup and exit fades always run uncapped. Slow, soft motion (aurora, drifting particles, gradients)
looks the same at 30 as at 144. Leave it out for content that follows the
mouse or plays video. Godot wallpapers use their own `godotFps` instead.

## 2. Render soft or expensive effects at lower resolution

Put the effect in a layer with a smaller texture. Qt renders the item into that
texture and stretches it over the screen:

```qml
ShaderEffect {
    anchors.fill: parent
    layer.enabled: true
    layer.smooth: true
    layer.textureSize: Qt.size(width / 2, height / 2)
    fragmentShader: "aurora.frag"
}
```

Aurora: 9.1 % → 3.6 % at half size, 2.5 % at a third. A third showed more
grain in the jittered parts, so half is the usual choice for soft content.
Keep sharp things (stars, text, silhouettes) out of the layer and draw them at
full resolution.

**Trap: `scale` does not lower the cost.** A half-size `ShaderEffect` with
`scale: 2` still runs the fragment shader for every screen pixel it covers.
Measured: no difference at all.

## 3. Update slow elements less often than the screen

An element inside a layer is only redrawn when something in it changes. Step
its time so it changes a few times a second; between steps the window reuses
the cached texture:

```qml
ShaderEffect {
    property real time: Math.floor(root.time * 10) / 10  // 10 updates/s
    layer.enabled: true
}
```

Aurora's aurora pass at 10 Hz instead of 30: 3.6 % → 2.2 %. Use it for things
whose motion you would not see stepping: twinkling, a slow colour shift, a
clock's second hand.
Without `layer.enabled` the element is redrawn every frame anyway, and stepping
only makes the motion choppy.

## 4. Cache static parts only when they are expensive

`layer.enabled: true` on something that never changes renders it once. That
costs a full-size texture of video memory (3440×1440 × 4 bytes ≈ 20 MB per
layer), so only do it for a subtree that measured as expensive. Aurora's sky
and mountains were cheap; caching them saved nothing measurable, so they are
not cached.

## Shaders

Point `ShaderEffect` at the `.frag` or `.vert` source. The wallpaper and widget
processes compile it on load through `ShaderUrlInterceptor` (ScreenPlayCore)
into `<cache>/shaders/`, and live reload picks up edits. Do not commit `.qsb`
files for content. A compile error is logged by the wallpaper or widget process
under `screenplay.shader`.

## 5. Other things that keep the GPU busy

- `ParticleSystem`, `AnimatedImage` and `Animation`s keep running when hidden.
  Bind `running`/`paused` to visibility.
- Shader loops: the cost grows with steps × pixels. Prefer fewer steps plus a
  per-pixel jitter (see `aurora.frag`) to many steps.
- Size things with the screen (`height / 1080` as a unit), not fixed pixels:
  on a 4K screen fixed sizes look tiny and tempt you into extra layers.

## Measuring

Run the content in the real wallpaper process, then read the Windows GPU
counter for that process. Start the wallpaper the way `test_wallpaper_tester.py`
does: open the item's drawer, select monitor 0, then `btnLaunchContent`.
Wait about 3 s, then:

```powershell
$p = (Get-Process SPWallpaper | Select-Object -First 1).Id
$s = Get-Counter '\GPU Engine(*engtype_3D)\Utilization Percentage' -SampleInterval 1 -MaxSamples 6
$v = foreach ($set in $s) { ($set.CounterSamples | Where-Object { $_.InstanceName -like "pid_$($p)_*" } | Measure-Object CookedValue -Sum).Sum }
($v | Select-Object -Skip 1 | Measure-Object -Average).Average
```

The wallpaper process is `SPWallpaper` (widgets: `SPWidget`). To find the
expensive element, compare variants: edit the copy in
`Build/<preset>/ScreenPlay/Content/<folder>/` (not the source) and give items
`visible: false` one at a time. A trivial animated wallpaper reads 0 %, so
what you measure is your content. To restore the copy afterwards, delete
`Build/<preset>/ScreenPlay/content_copy.stamp` and build `ScreenPlayContent`;
the copy step only runs when a source file changed.
