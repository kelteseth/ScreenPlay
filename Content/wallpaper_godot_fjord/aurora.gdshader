// SPDX-License-Identifier: BSD-3-Clause
// Aurora curtains drawn on a dome behind the mountains. Kept out of the sky
// shader on purpose: a sky that uses TIME redraws its radiance map every frame.
// A curtain is a wavy line on the ground plane; the view ray samples it at
// stacked altitudes, so its rays stand upright with a bright lower edge and
// fade out upwards. The slice heights are jittered per pixel to hide the steps.
shader_type spatial;
render_mode unshaded, blend_add, depth_draw_never, cull_front, fog_disabled, shadows_disabled;

uniform sampler2D noise_texture : filter_linear_mipmap, repeat_enable;
uniform vec3 low_color : source_color = vec3(0.25, 1.0, 0.55);
uniform vec3 high_color : source_color = vec3(0.6, 0.3, 1.0);
uniform float intensity = 1.0;
uniform float speed = 0.02;
// Curtains thin out towards the sun on the right.
uniform float sun_side_fade = 4.0;

varying vec3 world_pos;

void vertex() {
	world_pos = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
}

float curtain(vec2 p, float depth, float t, float seed) {
	float wobble = texture(noise_texture, vec2(p.x * 0.03 + t * 0.4 + seed, seed)).r - 0.5;
	float line = depth + 1.1 * sin(p.x * 0.35 + t * 2.0 + seed * 6.0) + 0.5 * sin(p.x * 0.9 - t * 3.1) + wobble * 1.5;
	float d = p.y - line;
	float band = exp(-d * d * 6.0);
	// Fine rays along the curtain, drifting sideways.
	float rays = texture(noise_texture, vec2(p.x * 0.5 - t * 1.5 + seed, 0.37 + seed)).r;
	rays = rays * rays * rays * 5.0 + 0.5 * texture(noise_texture, vec2(p.x * 1.4 + t * 2.3, 0.71 + seed)).g;
	// Large bright and dim patches so the curtain is not even all along.
	float patches = smoothstep(0.3, 0.7, texture(noise_texture, vec2(p.x * 0.012 - t * 0.2, seed + 0.5)).r);
	return band * rays * (0.25 + patches);
}

void fragment() {
	vec3 dir = normalize(world_pos - CAMERA_POSITION_WORLD);
	vec3 acc = vec3(0.0);
	if (dir.y > 0.01) {
		float t = TIME * speed;
		float jitter = fract(sin(dot(FRAGCOORD.xy, vec2(12.9898, 78.233))) * 43758.5453);
		const int STEPS = 24;
		for (int i = 0; i < STEPS; i++) {
			float f = (float(i) + jitter) / float(STEPS);
			float altitude = 1.0 + f * 2.2;
			vec2 p = vec2(dir.x, -dir.z) * (altitude / dir.y);
			float c = curtain(p, 4.5, t, 0.0) + 0.7 * curtain(p, 8.0, t * 0.8, 0.43);
			vec3 col = mix(low_color, high_color, smoothstep(0.1, 0.8, f));
			acc += col * c * (exp(-f * 3.0) + 1.5 * exp(-f * 25.0)) * smoothstep(0.0, 0.04, f);
		}
		acc *= intensity / float(STEPS);
		acc *= smoothstep(0.01, 0.08, dir.y);
		acc *= 1.0 - smoothstep(-1.0, sun_side_fade, dir.x / dir.y);
	}
	ALBEDO = acc;
}
