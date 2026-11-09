// SPDX-License-Identifier: BSD-3-Clause
shader_type spatial;
render_mode cull_back;

uniform sampler2D noise_texture : filter_linear_mipmap_anisotropic, repeat_enable;
uniform vec3 water_color : source_color = vec3(0.02, 0.03, 0.06);
uniform float roughness = 0.06;
uniform float wave_strength = 0.18;
uniform float wave_speed = 0.6;
uniform float wave_scale = 0.9;
uniform float fade_distance = 25.0;

varying vec3 world_pos;

void vertex() {
	world_pos = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
}

// Sum of a few directional waves, returns the slope (d/dx, d/dz).
vec2 wave_slope(vec2 p, float t) {
	vec2 s = vec2(0.0);
	const vec3 waves[4] = vec3[](vec3(0.8, 0.6, 1.3), vec3(-0.5, 0.9, 2.1), vec3(0.2, -1.0, 3.7), vec3(-0.9, -0.3, 5.3));
	for (int i = 0; i < 4; i++) {
		vec2 d = normalize(waves[i].xy);
		float k = waves[i].z;
		float phase = dot(d, p) * k + t * sqrt(k) * 1.4;
		s += d * cos(phase) / k;
	}
	return s;
}

// Slope of the noise texture, used as a non-repeating ripple layer.
vec2 noise_slope(vec2 uv) {
	const float e = 1.0 / 512.0;
	float c = texture(noise_texture, uv).g;
	return vec2(texture(noise_texture, uv + vec2(e, 0.0)).g - c, texture(noise_texture, uv + vec2(0.0, e)).g - c) * 60.0;
}

void fragment() {
	float dist = length(world_pos - CAMERA_POSITION_WORLD);
	// Fade the ripples out with distance so far water stays calm and does not shimmer.
	float fade = wave_strength / (1.0 + dist / fade_distance);
	vec2 p = world_pos.xz * wave_scale;
	float t = TIME * wave_speed;
	// A second, rotated set breaks up the grid pattern the first set makes from far away.
	vec2 slope = wave_slope(p, t) + 0.5 * wave_slope(mat2(vec2(0.8, 0.6), vec2(-0.6, 0.8)) * p * 2.3 + 17.0, t * 1.4);
	// Gusts roughen some patches and leave calm slicks between them, like wind on a fjord.
	vec2 gust_uv = world_pos.xz * 0.00035 + vec2(-0.004, 0.001) * TIME;
	float gust = smoothstep(0.3, 0.75, texture(noise_texture, gust_uv).r);
	slope *= 0.35 + 1.3 * gust;
	slope += noise_slope(world_pos.xz * 0.004 + vec2(-0.003, 0.002) * TIME) * (0.4 + gust);
	slope += 0.5 * noise_slope(world_pos.xz * 0.013 + vec2(0.002, 0.004) * TIME);
	slope *= fade;
	vec3 n = normalize(vec3(-slope.x, 1.0, -slope.y));
	NORMAL = normalize((VIEW_MATRIX * vec4(n, 0.0)).xyz);
	ALBEDO = water_color * mix(0.7, 1.25, texture(noise_texture, world_pos.xz * 0.0012).b);
	ROUGHNESS = roughness * mix(0.6, 2.2, gust);
	METALLIC = 0.0;
	SPECULAR = 0.3;
}
