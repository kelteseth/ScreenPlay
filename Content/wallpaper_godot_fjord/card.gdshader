// SPDX-License-Identifier: BSD-3-Clause
// A painted prop on a flat card. The camera never moves, so a card facing it
// reads as a full prop for the cost of two triangles.
shader_type spatial;
render_mode cull_disabled, specular_disabled, depth_prepass_alpha;

uniform sampler2D albedo_texture : source_color, filter_linear_mipmap;
uniform vec3 tint : source_color = vec3(1.0);

void fragment() {
	vec4 tex = texture(albedo_texture, UV);
	ALBEDO = tex.rgb * tint;
	ALPHA = tex.a;
	ALPHA_SCISSOR_THRESHOLD = 0.5;
	ROUGHNESS = 0.8;
}
