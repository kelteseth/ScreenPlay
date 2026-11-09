#version 440

// Audio-reactive fragment shader for ScreenPlay widgets/wallpapers.
// Draws a radial spectrum: a circle whose outline waves outward per frequency
// band, on a fully transparent background - no backdrop, just the line. The
// live spectrum arrives as a 1D texture (`spectrum`, one texel per band) plus a
// few summary scalars. Output is premultiplied alpha so it blends cleanly over
// the desktop / wallpaper behind the widget.

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float time;
    float bass;
    float mid;
    float treble;
    float level;
    vec2 resolution;
};
layout(binding = 1) uniform sampler2D spectrum;

const float PI = 3.14159265;

void main()
{
    // Aspect-correct, centered coordinates in roughly [-1, 1].
    float aspect = resolution.x / max(resolution.y, 1.0);
    vec2 uv = qt_TexCoord0 * 2.0 - 1.0;
    uv.x *= aspect;

    float r = length(uv);
    float ang = atan(uv.y, uv.x);

    // Angle -> spectrum as a triangle wave over the full circle: seamless where
    // it wraps and mirror-symmetric left/right, with no fold seam. A slow drift
    // turns it gently (chill).
    float t = fract(ang / (2.0 * PI) + 0.5 + time * 0.006);
    float u = abs(t * 2.0 - 1.0);
    // textureLod (fixed level) avoids the derivative-based mip selection that
    // otherwise smears into a thin radial slit at the angle wrap / apexes.
    float amp = textureLod(spectrum, vec2(u, 0.5), 0.0).r;
    amp = pow(amp, 1.2); // gentle peaks

    // Calm base radius that breathes a little with bass; modest spike height so
    // it reads as a wavy line, not rays.
    float radius = 0.42 + bass * 0.06 + amp * 0.18;

    // Thin glowing contour that follows the radius.
    float d = abs(r - radius);
    float ring = 0.008 / (d + 0.008);
    ring *= 0.5 + level * 0.8;
    ring = min(ring, 1.4); // cap so loud spikes glow instead of streaking

    // Palette: cyan/magenta across the spectrum, drifting slowly.
    vec3 cyan = vec3(0.05, 0.75, 1.0);
    vec3 magenta = vec3(1.0, 0.18, 0.62);
    vec3 tint = mix(cyan, magenta, 0.5 - 0.5 * cos(u * PI + time * 0.08));

    vec3 col = tint * ring;
    float alpha = clamp(ring, 0.0, 1.0);

    // Premultiplied-alpha output: transparent except for the ring.
    fragColor = vec4(col, alpha) * qt_Opacity;
}
