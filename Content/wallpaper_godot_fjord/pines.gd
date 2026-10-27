# SPDX-License-Identifier: BSD-3-Clause
extends Node3D

# The MultiMesh files only hold the tree positions (written by build_models.py);
# the meshes come from the imported pines.glb, matched by node name.
@export var trees: PackedScene
@export var forests: Dictionary[String, MultiMesh] = {}


func _ready() -> void:
	var source := trees.instantiate()
	for tree_name in forests:
		var tree := source.find_child(tree_name) as MeshInstance3D
		if tree == null:
			push_warning("Pine mesh not found: " + tree_name)
			continue
		var multimesh: MultiMesh = forests[tree_name]
		multimesh.mesh = tree.mesh
		var forest := MultiMeshInstance3D.new()
		forest.multimesh = multimesh
		forest.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		add_child(forest)
	source.free()
