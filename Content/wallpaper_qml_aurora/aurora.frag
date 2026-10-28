#version 440

// Night sky with aurora curtains over two mountain ridges. The curtains work
// like the ones in the Fjord Cave Godot wallpaper: a curtain is a wavy line on
// a ground plane, and every pixel's view ray samples it at stacked altitudes,
// so its rays stand upright with a bright lower edge and fade out upwards. The
// slice heights are jittered per pixel to hide the steps.

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float time;
    float intensity;
    vec2 resolution;
    vec4 lowColor;
    vec4 highColor;
    vec4 skyColor;
};

const float HORIZON = 0.76;

float hash(float n)
{
    return fract(sin(n) * 43758.5453);
}

float hash2(vec2 p)
{
    return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453);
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

float ridge(float x, float scale, float height, float seed)
{
    float h = 0.0;
    float amplitude = 0.5;
    for (int i = 0; i < 4; i++) {
        // Folded noise gives sharp peaks instead of round hills.
        h += amplitude * (1.0 - abs(2.0 * noise(x * scale + seed) - 1.0));
        scale *= 2.1;
        amplitude *= 0.45;
    }
    return HORIZON + 0.02 - h * height;
}

void main()
{
    vec2 uv = qt_TexCoord0;
    float aspect = resolution.x / max(resolution.y, 1.0);
    vec3 dir = normalize(vec3((uv.x - 0.5) * aspect, (HORIZON - uv.y) * 1.2, -1.0));

    vec3 color = mix(skyColor.rgb, skyColor.rgb * 0.15, smoothstep(0.0, 0.7, dir.y));

    vec2 cell = floor(uv * resolution / 2.0);
    float star = step(0.998, hash2(cell)) * (0.3 + 0.7 * hash2(cell + 3.0));
    float twinkle = 0.6 + 0.4 * sin(time * 2.0 + hash2(cell + 7.0) * 40.0);
    color += vec3(star * twinkle * smoothstep(0.02, 0.2, dir.y) * 0.8);

    if (dir.y > 0.01) {
        float t = time * 0.02;
        float jitter = hash2(gl_FragCoord.xy);
        const int STEPS = 32;
        vec3 aurora = vec3(0.0);
        for (int i = 0; i < STEPS; i++) {
            float f = (float(i) + jitter) / float(STEPS);
            float altitude = 1.0 + f * 2.2;
            vec2 p = vec2(dir.x, -dir.z) * (altitude / dir.y);
            float c = curtain(p, 4.5, t, 0.0) + 0.7 * curtain(p, 8.0, t * 0.8, 0.43);
            vec3 tint = mix(lowColor.rgb, highColor.rgb, smoothstep(0.1, 0.8, f));
            aurora += tint * c * (exp(-f * 3.0) + 1.5 * exp(-f * 25.0)) * smoothstep(0.0, 0.04, f);
        }
        color += aurora * intensity / float(STEPS) * smoothstep(0.01, 0.08, dir.y);
    }

    // A soft glow on the horizon, lit by the aurora above it.
    color += lowColor.rgb * 0.12 * exp(-abs(uv.y - HORIZON) * 18.0);

    float far = ridge(uv.x * aspect, 1.4, 0.2, 3.0);
    float near = ridge(uv.x * aspect, 0.9, 0.14, 11.0) + 0.09;
    float px = 1.5 / resolution.y;
    vec3 farColor = mix(skyColor.rgb * 0.45, lowColor.rgb * 0.12, 0.4) * (1.0 - 0.5 * smoothstep(far, far + 0.15, uv.y));
    color = mix(color, farColor, smoothstep(far - px, far + px, uv.y));
    color = mix(color, skyColor.rgb * 0.08, smoothstep(near - px, near + px, uv.y));

    fragColor = vec4(color, 1.0) * qt_Opacity;
}
