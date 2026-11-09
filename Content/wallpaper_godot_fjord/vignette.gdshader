// SPDX-License-Identifier: BSD-3-Clause
shader_type canvas_item;

uniform vec3 tint : source_color = vec3(0.03, 0.01, 0.02);
uniform float strength : hint_range(0.0, 1.0) = 0.6;
uniform float inner = 0.35;
uniform float outer = 0.95;

void fragment() {
	vec2 d = (UV - 0.5) * 2.0;
	d.x *= 0.85;
	float v = smoothstep(inner, outer, length(d));
	COLOR = vec4(tint, v * v * strength);
}
