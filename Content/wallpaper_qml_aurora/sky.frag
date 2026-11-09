#version 440

// Night sky: a gradient, stars of different size and color, a few bright
// stars with a glint, and a faint milky way. Runs at full resolution so the
// stars stay sharp; the aurora is drawn on top of it at half resolution.

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float time;
    vec2 resolution;
    vec4 skyColor;
    vec4 lowColor;
};

const float HORIZON = 0.76;

float hash(vec2 p)
{
    return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453);
}

float noise(vec2 p)
{
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1.0, 0.0)), f.x),
        mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0, 1.0)), f.x), f.y);
}

float fbm(vec2 p)
{
    float v = 0.0;
    float a = 0.5;
    for (int i = 0; i < 5; i++) {
        v += a * noise(p);
        p *= 2.03;
        a *= 0.5;
    }
    return v;
}

// At most one star per grid cell, drawn as a soft round dot.
vec3 starLayer(vec2 px, float cellSize, float density, float size, float glint)
{
    vec2 cell = floor(px / cellSize);
    float h = hash(cell);
    if (h > density)
        return vec3(0.0);
    vec2 center = (cell + 0.2 + 0.6 * vec2(hash(cell + 1.7), hash(cell + 4.1))) * cellSize;
    vec2 d = px - center;
    float r = size * (0.5 + hash(cell + 9.3));
    float star = exp(-dot(d, d) / (r * r));
    // A thin cross on the brightest stars.
    star += glint * (exp(-abs(d.x) * 1.5) * exp(-abs(d.y) * 0.12) + exp(-abs(d.y) * 1.5) * exp(-abs(d.x) * 0.12)) * 0.25;
    float twinkle = 0.65 + 0.35 * sin(time * (1.0 + 2.0 * hash(cell + 2.2)) + h * 60.0);
    vec3 tint = mix(vec3(0.7, 0.8, 1.0), vec3(1.0, 0.88, 0.7), hash(cell + 5.5));
    return tint * star * twinkle;
}

void main()
{
    vec2 uv = qt_TexCoord0;
    vec2 px = uv * resolution;
    // Star sizes are in pixels at 1080p.
    float unit = resolution.y / 1080.0;

    float up = clamp((HORIZON - uv.y) / HORIZON, 0.0, 1.0);
    vec3 color = mix(skyColor.rgb * 1.4, skyColor.rgb * 0.12, pow(up, 0.6));
    color += lowColor.rgb * 0.05 * exp(-up * 8.0);

    // Milky way: a diagonal band of soft clouds with many more small stars.
    float band = uv.y - (0.1 + 0.25 * uv.x);
    float inBand = exp(-band * band * 30.0);
    float clouds = fbm(px / (180.0 * unit) + vec2(3.0, 7.0));
    color += vec3(0.5, 0.55, 0.75) * inBand * smoothstep(0.35, 0.9, clouds) * 0.12;

    vec3 stars = starLayer(px, 7.0 * unit, 0.025 + 0.25 * inBand * clouds, 0.7 * unit, 0.0);
    stars += starLayer(px + 1000.0, 22.0 * unit, 0.08, 1.1 * unit, 0.0);
    stars += starLayer(px + 3000.0, 140.0 * unit, 0.12, 1.6 * unit, 1.0);
    color += stars * smoothstep(0.0, 0.25, up);

    fragColor = vec4(color, 1.0) * qt_Opacity;
}
