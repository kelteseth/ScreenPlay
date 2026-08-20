#version 440

// Audio-reactive fragment shader for ScreenPlay widgets/wallpapers.
// The QML side feeds a handful of scalar uniforms derived from the live
// spectrum (bass/mid/treble/level) plus a running time. Everything below is
// GPU work, so it stays smooth even at wallpaper resolution.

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

// Cheap 2D value noise.
float hash(vec2 p)
{
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float noise(vec2 p)
{
    vec2 i = floor(p);
    vec2 f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    float a = hash(i);
    float b = hash(i + vec2(1.0, 0.0));
    float c = hash(i + vec2(0.0, 1.0));
    float d = hash(i + vec2(1.0, 1.0));
    return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);
}

void main()
{
    // Aspect-correct, centered coordinates in roughly [-1, 1].
    float aspect = resolution.x / max(resolution.y, 1.0);
    vec2 uv = qt_TexCoord0 * 2.0 - 1.0;
    uv.x *= aspect;

    float r = length(uv);
    float a = atan(uv.y, uv.x);

    // Bass drives the pulsing core radius, treble adds high-frequency ripples.
    float ring = 0.35 + bass * 0.45;
    float ripple = sin(a * 12.0 + time * 2.0) * treble * 0.05;
    float d = abs(r - ring - ripple);

    // Flowing noise field modulated by the mids.
    float n = noise(uv * (3.0 + mid * 6.0) + vec2(time * 0.25, -time * 0.2));
    n += 0.5 * noise(uv * 8.0 - time * 0.4);

    // Glow that tightens as the overall level rises.
    float glow = 0.02 / (d + 0.02);
    glow *= 0.6 + level * 1.6;

    // Color: hue rotates with time and treble, brightened by the glow + noise.
    vec3 baseA = vec3(0.05, 0.6, 1.0);   // cyan
    vec3 baseB = vec3(1.0, 0.15, 0.55);  // magenta
    vec3 col = mix(baseA, baseB, 0.5 + 0.5 * sin(time * 0.5 + treble * 4.0 + r * 3.0));
    col *= glow;
    col += baseB * pow(n, 3.0) * (0.3 + bass * 0.8);

    // Radial vignette to keep the edges calm.
    col *= smoothstep(1.4, 0.2, r);

    // Tone map so bright beats do not blow out.
    col = col / (col + vec3(1.0));

    fragColor = vec4(col, 1.0) * qt_Opacity;
}
