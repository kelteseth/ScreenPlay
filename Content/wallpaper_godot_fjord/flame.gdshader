// SPDX-License-Identifier: BSD-3-Clause
shader_type spatial;
render_mode unshaded, blend_add, depth_draw_never, cull_disabled, shadows_disabled;

uniform vec3 core_color : source_color = vec3(1.0, 0.82, 0.45);
uniform vec3 edge_color : source_color = vec3(1.0, 0.30, 0.04);
uniform float intensity = 3.0;
uniform float speed = 1.0;
instance uniform float seed = 0.0;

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

void vertex() {
	// Billboard that only turns around the vertical axis.
	MODELVIEW_MATRIX = VIEW_MATRIX * mat4(
			vec4(normalize(cross(vec3(0.0, 1.0, 0.0), INV_VIEW_MATRIX[2].xyz)), 0.0),
			vec4(0.0, 1.0, 0.0, 0.0),
			vec4(normalize(cross(INV_VIEW_MATRIX[0].xyz, vec3(0.0, 1.0, 0.0))), 0.0),
			MODEL_MATRIX[3]);
	MODELVIEW_MATRIX = MODELVIEW_MATRIX * mat4(
			vec4(length(MODEL_MATRIX[0].xyz), 0.0, 0.0, 0.0),
			vec4(0.0, length(MODEL_MATRIX[1].xyz), 0.0, 0.0),
			vec4(0.0, 0.0, length(MODEL_MATRIX[2].xyz), 0.0),
			vec4(0.0, 0.0, 0.0, 1.0));
	MODELVIEW_NORMAL_MATRIX = mat3(MODELVIEW_MATRIX);
}

void fragment() {
	vec2 uv = vec2(UV.x, 1.0 - UV.y);
	float t = TIME * speed + seed * 17.0;
	float n = vnoise(vec2(uv.x * 4.0 + seed * 3.0, uv.y * 3.0 - t * 2.6)) * 0.65
			+ vnoise(vec2(uv.x * 9.0 - seed, uv.y * 6.0 - t * 4.1)) * 0.35;
	float x = (uv.x - 0.5) * 2.0 + (n - 0.5) * 0.7 * uv.y;
	float width = mix(0.85, 0.05, pow(uv.y, 0.8));
	float shape = 1.0 - smoothstep(width * 0.5, width, abs(x));
	shape *= smoothstep(0.0, 0.12, uv.y);
	float flame = shape * (0.35 + n) - uv.y * 0.6;
	float a = smoothstep(0.02, 0.45, flame);
	vec3 col = mix(edge_color, core_color, smoothstep(0.3, 0.75, flame));
	ALBEDO = col * a * intensity;
}
