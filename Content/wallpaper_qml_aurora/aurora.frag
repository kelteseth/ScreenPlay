#version 440

// Aurora curtains. They work like the ones in the Fjord Cave Godot wallpaper:
// a curtain is a wavy line on a ground plane, and every pixel's view ray
// samples it at stacked altitudes, so its rays stand upright with a bright
// lower edge and fade out upwards. The slice heights are jittered per pixel to
// hide the steps. The colors drift through the ScreenPlay palette along the
// curtains. Alpha is 0, so with Qt's premultiplied blending the aurora adds
// its light to the sky below instead of covering it.

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float time;
    float intensity;
    float colorful;
    vec2 resolution;
    vec4 lowColor;
    vec4 highColor;
};

const float HORIZON = 0.76;

// The colors of the shine on an active timeline (RainbowGradient.qml).
const vec3 PALETTE[8] = vec3[8](
    vec3(0.969, 0.584, 0.200),
    vec3(0.953, 0.439, 0.333),
    vec3(0.937, 0.306, 0.482),
    vec3(0.631, 0.400, 0.671),
    vec3(0.314, 0.451, 0.722),
    vec3(0.063, 0.596, 0.678),
    vec3(0.027, 0.702, 0.608),
    vec3(0.435, 0.729, 0.510));

vec3 palette(float x)
{
    x = fract(x) * 8.0;
    int i = int(floor(x));
    return mix(PALETTE[i], PALETTE[(i + 1) % 8], smoothstep(0.0, 1.0, fract(x)));
}

float hash(float n)
{
    return fract(sin(n) * 43758.5453);
}

float noise(float x)
{
    float i = floor(x);
    float f = fract(x);
    f = f * f * (3.0 - 2.0 * f);
    return mix(hash(i), hash(i + 1.0), f);
}

float curtain(vec2 p, float depth, float t, float seed)
{
    float wobble = noise(p.x * 0.15 + t * 2.0 + seed * 50.0) - 0.5;
    float line = depth + 1.1 * sin(p.x * 0.35 + t * 2.0 + seed * 6.0) + 0.5 * sin(p.x * 0.9 - t * 3.1) + wobble * 1.5;
    float d = p.y - line;
    float band = exp(-d * d * 6.0);
    // Fine rays along the curtain, drifting sideways.
    float rays = noise(p.x * 2.5 - t * 7.5 + seed * 80.0);
    rays = rays * rays * rays * 5.0 + 0.5 * noise(p.x * 7.0 + t * 11.5 + seed * 30.0);
    // Large bright and dim patches so the curtain is not even all along.
    float patches = smoothstep(0.3, 0.7, noise(p.x * 0.06 - t + seed * 20.0));
    return band * rays * (0.25 + patches);
}

void main()
{
    vec2 uv = qt_TexCoord0;
    float aspect = resolution.x / max(resolution.y, 1.0);
    vec3 dir = normalize(vec3((uv.x - 0.5) * aspect, (HORIZON - uv.y) * 1.2, -1.0));

    vec3 aurora = vec3(0.0);
    if (dir.y > 0.01) {
        float t = time * 0.02;
        float jitter = fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453);
        const int STEPS = 32;
        for (int i = 0; i < STEPS; i++) {
            float f = (float(i) + jitter) / float(STEPS);
            float altitude = 1.0 + f * 2.2;
            vec2 p = vec2(dir.x, -dir.z) * (altitude / dir.y);
            float c = curtain(p, 4.5, t, 0.0) + 0.7 * curtain(p, 8.0, t * 0.8, 0.43);
            vec3 classic = mix(lowColor.rgb, highColor.rgb, smoothstep(0.1, 0.8, f));
            // The palette is muted for UI use; deepen and brighten it for the sky.
            vec3 shine = pow(palette(p.x * 0.04 + t * 1.5 + f * 0.3), vec3(1.4)) * 2.6;
            vec3 tint = mix(classic, shine, colorful);
            aurora += tint * c * (exp(-f * 3.0) + 1.5 * exp(-f * 25.0)) * smoothstep(0.0, 0.04, f);
        }
        aurora *= intensity / float(STEPS) * smoothstep(0.01, 0.08, dir.y);
    }

    fragColor = vec4(aurora * qt_Opacity, 0.0);
}
