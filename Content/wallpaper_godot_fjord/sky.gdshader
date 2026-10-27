// SPDX-License-Identifier: BSD-3-Clause
shader_type sky;

uniform vec3 zenith_color : source_color = vec3(0.10, 0.11, 0.26);
uniform vec3 mid_color : source_color = vec3(0.42, 0.24, 0.38);
uniform vec3 horizon_color : source_color = vec3(1.0, 0.52, 0.30);
uniform vec3 sun_color : source_color = vec3(1.0, 0.78, 0.48);
uniform vec3 cloud_color : source_color = vec3(0.95, 0.45, 0.38);
uniform float sun_size = 0.9994;
uniform float sun_energy = 6.0;
uniform float cloud_cover = 0.55;
// The cave is high up, so the sea ends below eye level: about 222 m down at the
// camera's 6 km far plane. The whole sky is shifted down to meet it there,
// otherwise a second, empty horizon shows between the sea and the sky.
uniform float horizon_dip = 0.037;

float hash(vec2 p) {
	return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

float vnoise(vec2 p) {
	vec2 i = floor(p);
	vec2 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash(i), hash(i + vec2(1.0, 0.0)), f.x),
			mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0, 1.0)), f.x), f.y);
}

void sky() {
	vec3 dir = normalize(vec3(EYEDIR.x, EYEDIR.y + horizon_dip, EYEDIR.z));
	float h = max(dir.y, 0.0);
	vec3 col = mix(horizon_color, mid_color, smoothstep(0.0, 0.18, h));
	col = mix(col, zenith_color, smoothstep(0.08, 0.4, h));

	float sd = max(dot(dir, LIGHT0_DIRECTION), 0.0);
	// The glow is squashed vertically so it hugs the horizon like a real sunset.
	vec3 flat_dir = normalize(vec3(dir.x, dir.y * 2.5, dir.z));
	float wide = max(dot(flat_dir, normalize(vec3(LIGHT0_DIRECTION.x, LIGHT0_DIRECTION.y * 2.5, LIGHT0_DIRECTION.z))), 0.0);
	col += sun_color * (pow(wide, 6.0) * 0.55 + pow(sd, 90.0) * 0.9);
	col += sun_color * smoothstep(sun_size, sun_size + 0.0003, sd) * sun_energy;

	// Long thin cloud streaks, stretched along the horizon.
	if (dir.y > 0.0) {
		vec2 uv = dir.xz / (dir.y + 0.08);
		float n = vnoise(uv * vec2(0.6, 3.2)) * 0.6 + vnoise(uv * vec2(1.5, 7.0)) * 0.4;
		float cloud = smoothstep(cloud_cover, cloud_cover + 0.25, n) * smoothstep(0.02, 0.1, h) * (1.0 - smoothstep(0.25, 0.55, h));
		vec3 lit = mix(cloud_color * 0.55, sun_color * 1.3, pow(wide, 3.0));
		col = mix(col, lit, cloud * 0.75);
	}

	if (dir.y < 0.0) {
		col = mix(horizon_color, vec3(0.05, 0.04, 0.08), smoothstep(0.0, 0.1, -dir.y));
	}
	COLOR = col;
}
