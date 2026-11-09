extends Node3D

# ScreenPlay sends the properties from project.json one key at a time, and only
# the ones the user changed, so the defaults here and in the scene must match
# the "value" fields in project.json.

@onready var pivot: Node3D = $Pivot
@onready var cube_material: StandardMaterial3D = ($Pivot/Cube as MeshInstance3D).mesh.material
@onready var label: Label3D = $Label

var spin_speed := 0.8
var _time := 0.0


func _process(delta: float) -> void:
	_time += delta
	pivot.rotate_y(spin_speed * delta)
	pivot.position.y = 1.2 + 0.12 * sin(_time * 1.5)


func set_wallpaper_property(key: String, value: Variant) -> void:
	match key:
		"cubeColor":
			cube_material.albedo_color = Color(value)
		"spinSpeed":
			spin_speed = float(value)
		"text":
			label.text = str(value)
