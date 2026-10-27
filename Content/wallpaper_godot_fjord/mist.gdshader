// SPDX-License-Identifier: BSD-3-Clause
// A drifting sheet of mist low over the fjord. It fades out where it meets the
// cliffs and the water so no hard intersection lines show.
shader_type spatial;
render_mode unshaded, blend_mix, depth_draw_never, cull_disabled, shadows_disabled, fog_disabled;

uniform sampler2D noise_texture : filter_linear_mipmap, repeat_enable;
uniform sampler2D depth_texture : hint_depth_texture, filter_linear;
uniform vec3 mist_color : source_color = vec3(0.66, 0.52, 0.68);
uniform float density : hint_range(0.0, 1.0) = 0.45;
uniform float speed = 0.004;
uniform float soft_distance = 40.0;

varying vec3 world_pos;

void vertex() {
	world_pos = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
}

void fragment() {
	vec2 wind = vec2(-1.0, 0.25) * TIME * speed;
	float a = texture(noise_texture, world_pos.xz * 0.00025 + wind).r;
	float b = texture(noise_texture, world_pos.xz * 0.0009 - wind * 1.7).g;
	float mist = smoothstep(0.42, 0.8, a * 0.6 + b * 0.4);

	float scene_depth = texture(depth_texture, SCREEN_UV).r;
	vec4 scene_view = INV_PROJECTION_MATRIX * vec4(SCREEN_UV * 2.0 - 1.0, scene_depth, 1.0);
	float behind = -scene_view.z / scene_view.w + VERTEX.z;
	float soft = smoothstep(0.0, soft_distance, behind);

	float dist = length(world_pos - CAMERA_POSITION_WORLD);
	float far = 1.0 - smoothstep(3500.0, 5500.0, dist);
	ALBEDO = mist_color;
	ALPHA = mist * density * soft * far;
}
