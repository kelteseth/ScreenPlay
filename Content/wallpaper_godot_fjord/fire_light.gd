# SPDX-License-Identifier: BSD-3-Clause
extends OmniLight3D

@export var base_energy := 3.2
@export var flicker := 0.18

var _time := 0.0


func _process(delta: float) -> void:
	_time += delta
	var wobble := sin(_time * 7.3) * 0.5 + sin(_time * 13.1 + 1.7) * 0.3 + sin(_time * 23.9 + 0.4) * 0.2
	light_energy = base_energy * (1.0 + wobble * flicker)
