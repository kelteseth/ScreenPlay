// SPDX-License-Identifier: BSD-3-Clause
// Pine needles and bark that bend in the wind, dusted with snow on top. Each
// instance carries the baked sun light of its spot in INSTANCE_CUSTOM (sun
// visibility at 1, 6 and 16 degrees, ambient occlusion), like the terrain.
shader_type spatial;
render_mode cull_disabled, specular_disabled;

uniform sampler2D albedo_texture : source_color, filter_linear_mipmap;
uniform sampler2D noise_texture : filter_linear_mipmap, repeat_enable;
uniform vec3 tint : source_color = vec3(1.0);
uniform float alpha_cutoff = 0.5;
uniform float snow_amount = 0.45;
uniform vec3 snow_color : source_color = vec3(0.85, 0.9, 1.0);
uniform float wind_strength = 0.35;
uniform float wind_speed = 1.1;
uniform vec3 wind_direction = vec3(-1.0, 0.0, 0.2);
uniform float sun_height = 0.0;

varying vec3 world_normal;
varying float sun_visibility;
varying float occlusion;

void vertex() {
	vec3 origin = MODEL_MATRIX[3].xyz;
	float t = TIME * wind_speed + dot(origin, vec3(0.05, 0.0, 0.07));
	// Slow sway plus a gust that rolls through the forest.
	float gust = 0.6 + 0.4 * sin(t * 0.37 + origin.x * 0.01);
	float sway = (sin(t) * 0.6 + sin(t * 2.3 + 1.3) * 0.25 + 0.5) * gust;
	vec3 dir = normalize(wind_direction);
	vec3 local_dir = (inverse(MODEL_MATRIX) * vec4(dir, 0.0)).xyz;
	VERTEX += local_dir * COLOR.r * sway * wind_strength * length(MODEL_MATRIX[1].xyz) * 0.6;
	world_normal = normalize((MODEL_MATRIX * vec4(NORMAL, 0.0)).xyz);
	vec4 baked = INSTANCE_CUSTOM;
	sun_visibility = mix(mix(baked.r, baked.g, smoothstep(1.0, 6.0, sun_height)), baked.b, smoothstep(6.0, 16.0, sun_height));
	occlusion = baked.a;
}

void fragment() {
	vec4 tex = texture(albedo_texture, UV);
	if (tex.a < alpha_cutoff) {
		discard;
	}
	vec3 n = texture(noise_texture, UV * 3.0).rgb;
	float snow = smoothstep(0.15, 0.6, world_normal.y + (n.b - 0.5) * 0.6) * snow_amount;
	ALBEDO = mix(tex.rgb * tint, snow_color, snow);
	ROUGHNESS = 0.9;
	AO = occlusion;
	AO_LIGHT_AFFECT = 0.0;
}

void light() {
	float diffuse = clamp((dot(NORMAL, LIGHT) + 0.5) / 1.5, 0.0, 1.0);
	float shadow = LIGHT_IS_DIRECTIONAL ? sun_visibility : 1.0;
	DIFFUSE_LIGHT += LIGHT_COLOR * ATTENUATION * diffuse * shadow / PI;
}
