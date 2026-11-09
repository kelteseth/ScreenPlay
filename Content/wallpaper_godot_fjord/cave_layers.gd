# SPDX-License-Identifier: BSD-3-Clause
extends Node3D

# Moves the imported cave meshes onto their own render layer, so the sunset
# light (which leaves that layer out) does not shine through the rock.
@export_flags_3d_render var render_layers := 2


func _ready() -> void:
	_apply(self)


func _apply(node: Node) -> void:
	for child in node.get_children():
		if child is VisualInstance3D:
			child.layers = render_layers
		_apply(child)
