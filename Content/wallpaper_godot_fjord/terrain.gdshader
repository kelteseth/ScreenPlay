// SPDX-License-Identifier: BSD-3-Clause
// Hand-painted cliff texture on steep sides, a ground texture on flat parts and
// snow on everything that faces up. Snow thins out inside the cave, where the
// fire keeps it warm. The fjord carries baked sun shadows in its vertex colors
// (see build_models.py); meshes without vertex colors are fully lit.
shader_type spatial;
render_mode specular_disabled;

uniform sampler2D rock_texture : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D ground_texture : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D snow_texture : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D noise_texture : filter_linear_mipmap, repeat_enable;
uniform vec3 rock_tint : source_color = vec3(1.0);
uniform float rock_scale = 0.08;
uniform float ground_scale = 0.15;
uniform float snow_scale = 0.06;
uniform vec3 snow_tint : source_color = vec3(1.0);
uniform float snow_amount : hint_range(0.0, 1.0) = 0.6;
uniform float snow_sharpness = 6.0;
// Snow fades out for world z above this (the cave lies at positive z).
uniform float cave_start_z = -4.6;
uniform float cave_end_z = -2.8;
// Sun height in degrees; picks between the shadows baked for 1, 6 and 16 degrees.
uniform float sun_height = 0.0;
// Painted look: light wraps a little around the form, then falls off quickly.
uniform float wrap = 0.25;

varying vec3 world_pos;
varying vec3 world_normal;
varying float sun_visibility;

void vertex() {
	world_pos = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	world_normal = normalize((MODEL_MATRIX * vec4(NORMAL, 0.0)).xyz);
	sun_visibility = mix(mix(COLOR.r, COLOR.g, smoothstep(1.0, 6.0, sun_height)), COLOR.b, smoothstep(6.0, 16.0, sun_height));
}

void fragment() {
	vec3 w = pow(abs(world_normal), vec3(4.0));
	w /= w.x + w.y + w.z;
	vec3 p = world_pos * rock_scale;
	// v runs along -y on the side projections so the painted top-light points up.
	vec3 side = texture(rock_texture, vec2(p.z, -p.y)).rgb * w.x + texture(rock_texture, vec2(p.x, -p.y)).rgb * w.z;
	vec3 ground = texture(ground_texture, world_pos.xz * ground_scale).rgb;
	vec3 rock = (side + ground * w.y) * rock_tint;
	// A large scale variation pass so far cliffs do not show the tiling.
	vec3 big = texture(noise_texture, world_pos.xz * 0.002).rgb;
	rock *= 0.82 + 0.36 * big.r;

	vec3 n = texture(noise_texture, world_pos.xz * 0.05 + world_pos.y * 0.03).rgb;
	float inside = smoothstep(cave_start_z, cave_end_z, world_pos.z);
	float amount = snow_amount * (1.0 - inside);
	float up = world_normal.y + (n.g - 0.5) * 0.5 + (n.b - 0.5) * 0.15;
	float snow = clamp((up - (1.0 - amount)) * snow_sharpness, 0.0, 1.0) * clamp(amount * 4.0, 0.0, 1.0);
	// Snow settles in the dark crevices first.
	snow = clamp(snow + (0.3 - dot(rock, vec3(0.33))) * snow * 0.6, 0.0, 1.0);
	vec3 snow_col = texture(snow_texture, world_pos.xz * snow_scale).rgb * snow_tint;
	snow_col *= mix(0.78, 1.0, smoothstep(0.35, 0.95, world_normal.y));

	ALBEDO = mix(rock, snow_col, snow);
	ROUGHNESS = mix(0.95, 0.75, snow);
	AO = COLOR.a;
	AO_LIGHT_AFFECT = 0.0;
}

void light() {
	float ndl = dot(NORMAL, LIGHT);
	float diffuse = smoothstep(0.0, 1.0, (ndl + wrap) / (1.0 + wrap));
	float shadow = LIGHT_IS_DIRECTIONAL ? sun_visibility : 1.0;
	DIFFUSE_LIGHT += LIGHT_COLOR * ATTENUATION * diffuse * shadow / PI;
}
