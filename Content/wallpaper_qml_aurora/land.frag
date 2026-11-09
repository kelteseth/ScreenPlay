#version 440

// Three mountain ridges in front of the sky: snowy peaks far away, a hazy
// middle ridge and a dark near ridge with pine trees. The ridge tops catch a
// little of the aurora's light. Runs at full resolution for sharp edges.

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float time;
    float colorful;
    vec2 resolution;
    vec4 skyColor;
    vec4 lowColor;
};

const float HORIZON = 0.76;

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

// Folded noise gives sharp peaks instead of round hills. Returns 0..1.
float peaks(float x, float scale, float seed, int octaves)
{
    float h = 0.0;
    float amplitude = 0.5;
    float total = 0.0;
    for (int i = 0; i < 7; i++) {
        if (i >= octaves)
            break;
        h += amplitude * (1.0 - abs(2.0 * noise(x * scale + seed) - 1.0));
        total += amplitude;
        scale *= 2.15;
        amplitude *= 0.48;
    }
    return h / total;
}

// Pines as a row of jagged triangles. Returns the tree height at x.
float pines(float x, float width, float height)
{
    float cell = floor(x / width);
    float local = fract(x / width) - 0.5 - 0.3 * (hash(cell) - 0.5);
    float h = height * (0.4 + 0.6 * hash(cell + 3.1)) * step(0.25, hash(cell + 7.7));
    float profile = max(0.0, 1.0 - abs(local) * 2.4);
    // Branch tiers make the outline saw-toothed.
    profile *= 0.85 + 0.15 * fract(profile * 4.0);
    return h * profile;
}

void main()
{
    vec2 uv = qt_TexCoord0;
    float aspect = resolution.x / max(resolution.y, 1.0);
    float x = uv.x * aspect;
    float px = 1.2 / resolution.y;

    vec3 glow = mix(lowColor.rgb, vec3(0.937, 0.306, 0.482), colorful * (0.5 + 0.5 * sin(time * 0.05)));

    vec4 color = vec4(0.0);

    // Far snowy peaks.
    float farH = peaks(x, 1.3, 3.0, 7);
    float farTop = HORIZON + 0.03 - farH * 0.24;
    if (uv.y > farTop - px) {
        float depth = uv.y - farTop;
        vec3 rock = mix(skyColor.rgb * 0.7, glow * 0.1, 0.25);
        // Snow only on the highest peaks, with a ragged lower edge.
        float snowLine = (farH - 0.58) * 0.14 + 0.008 * (noise(x * 60.0) - 0.5);
        float snow = smoothstep(0.0, 0.003, snowLine - depth) * smoothstep(0.58, 0.68, farH);
        vec3 c = mix(rock, mix(skyColor.rgb * 1.5, glow * 0.5, 0.3), snow * 0.8);
        c += glow * 0.25 * exp(-depth * 600.0);
        c *= 1.0 - 0.5 * smoothstep(0.0, 0.2, depth);
        color = vec4(c, smoothstep(farTop - px, farTop + px, uv.y));
    }

    // Hazy middle ridge.
    float midTop = HORIZON + 0.07 - peaks(x, 0.8, 11.0, 6) * 0.12;
    float midMask = smoothstep(midTop - px, midTop + px, uv.y);
    vec3 midColor = mix(skyColor.rgb * 0.38, glow * 0.06, 0.3) + glow * 0.12 * exp(-(uv.y - midTop) * 400.0);
    midColor *= 1.0 - 0.4 * smoothstep(0.0, 0.15, uv.y - midTop);
    color = mix(color, vec4(midColor, 1.0), midMask);

    // Dark near ridge with pines.
    float nearTop = HORIZON + 0.13 - peaks(x, 0.5, 23.0, 5) * 0.08;
    nearTop -= max(pines(x, 0.022, 0.075), pines(x + 0.37, 0.031, 0.05));
    float nearMask = smoothstep(nearTop - px, nearTop + px, uv.y);
    vec3 nearColor = skyColor.rgb * 0.06 + glow * 0.05 * exp(-(uv.y - nearTop) * 300.0);
    color = mix(color, vec4(nearColor, 1.0), nearMask);

    fragColor = vec4(color.rgb * color.a, color.a) * qt_Opacity;
}
