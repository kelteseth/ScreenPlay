# SPDX-License-Identifier: BSD-3-Clause
extends Node3D

# ScreenPlay sends the properties from project.json as single key/value
# messages. Only values the user changed arrive, so the defaults here and in
# the scene must match the "value" fields in project.json.

const PINE_MATERIALS: Array[ShaderMaterial] = [
	preload("res://materials/pine_leaves.tres"),
	preload("res://materials/pine_bark.tres"),
]
# Materials with sun shadows baked for a few sun heights (see build_models.py).
const BAKED_MATERIALS: Array[ShaderMaterial] = [
	preload("res://materials/mountains.tres"),
	preload("res://materials/pine_leaves.tres"),
	preload("res://materials/pine_bark.tres"),
]
# Fire volume at a setting of 1.
const FIRE_SOUND_DB := -4.0

@onready var environment: Environment = $WorldEnvironment.environment
@onready var sky: ShaderMaterial = environment.sky.sky_material
@onready var sun: DirectionalLight3D = $Sun
@onready var aurora: MeshInstance3D = $Aurora
@onready var mist: Array[MeshInstance3D] = [$MistLow, $MistHigh]
@onready var mist_material: ShaderMaterial = ($MistLow.mesh as PlaneMesh).material
@onready var water: ShaderMaterial = ($Water.mesh as PlaneMesh).material
@onready var fire_light: OmniLight3D = $Campfire/FireLight
@onready var flames: Array[MeshInstance3D] = [$Campfire/Flame1, $Campfire/Flame2, $Campfire/Flame3]
@onready var flame_material: ShaderMaterial = ($Campfire/Flame1.mesh as QuadMesh).material
@onready var embers: CPUParticles3D = $Campfire/Embers
@onready var snow: Array[GPUParticles3D] = [$WindSnow, $MouthFlurry]
@onready var vignette: ColorRect = $Vignette/Shade
@onready var sword: Decal = $Props/Sword
@onready var frost: Decal = $Props/Frost
@onready var fire_sound: AudioStreamPlayer3D = $Campfire/FireSound
# The player is started and stopped from here rather than with autoplay:
# autoplay starts it on its first frame, after the host has already applied
# the settings, and would undo the sound turned off.
var _fire_sound_level := 0.15
var _fire_on := true

var _snow_amounts: Array[int] = []
var _snow_velocity: Array[Vector2] = []


func _ready() -> void:
	(fire_sound.stream as AudioStreamOggVorbis).loop = true
	_apply_fire_sound()
	for particles in snow:
		_snow_amounts.append(particles.amount)
		var mat := particles.process_material as ParticleProcessMaterial
		_snow_velocity.append(Vector2(mat.initial_velocity_min, mat.initial_velocity_max))


func set_wallpaper_property(key: String, value: Variant) -> void:
	match key:
		"fogDensity":
			environment.fog_density = float(value) * 0.0007
		"fogColor":
			environment.fog_light_color = Color(value)
		"mistDensity":
			mist_material.set_shader_parameter("density", float(value))
			for sheet in mist:
				sheet.visible = float(value) > 0.0
			environment.fog_height_density = float(value) * 0.005
		"mistColor":
			mist_material.set_shader_parameter("mist_color", Color(value))
		"sunHeight":
			sun.rotation.x = -deg_to_rad(float(value))
			for mat in BAKED_MATERIALS:
				mat.set_shader_parameter("sun_height", float(value))
		"sunColor":
			sky.set_shader_parameter("sun_color", Color(value))
			# The light itself is paler than the disc, or the snow turns orange.
			sun.light_color = Color(value).lerp(Color.WHITE, 0.35)
		"sunBrightness":
			sun.light_energy = float(value)
		"horizonColor":
			sky.set_shader_parameter("horizon_color", Color(value))
		"skyColor":
			sky.set_shader_parameter("mid_color", Color(value))
		"zenithColor":
			sky.set_shader_parameter("zenith_color", Color(value))
		"cloudCover":
			sky.set_shader_parameter("cloud_cover", 1.0 - float(value))
		"auroraEnabled":
			aurora.visible = bool(value)
		"auroraBrightness":
			_aurora_material().set_shader_parameter("intensity", float(value) * 2.5)
		"auroraSpeed":
			_aurora_material().set_shader_parameter("speed", float(value) * 0.02)
		"auroraColorLow":
			_aurora_material().set_shader_parameter("low_color", Color(value))
		"auroraColorHigh":
			_aurora_material().set_shader_parameter("high_color", Color(value))
		"waterColor":
			water.set_shader_parameter("water_color", Color(value))
		"waves":
			water.set_shader_parameter("wave_strength", float(value) * 0.18)
		"fireEnabled":
			for node: Node3D in [fire_light, embers] + flames:
				node.visible = bool(value)
			_fire_on = bool(value)
			_apply_fire_sound()
		"fireBrightness":
			fire_light.base_energy = float(value) * 3.4
			flame_material.set_shader_parameter("intensity", float(value) * 3.0)
		"fireColor":
			fire_light.light_color = Color(value)
		"swordEnabled":
			sword.visible = bool(value)
			frost.visible = bool(value)
		"runeGlow":
			sword.emission_energy = float(value) * 0.6
			$Props/Sword/FrostLight.light_energy = float(value) * 0.12
		"fireSound":
			_fire_sound_level = float(value)
			_apply_fire_sound()
		"snowAmount":
			for i in snow.size():
				snow[i].visible = float(value) > 0.0
				snow[i].amount = maxi(1, int(_snow_amounts[i] * float(value)))
		"wind":
			for i in snow.size():
				var mat := snow[i].process_material as ParticleProcessMaterial
				mat.initial_velocity_min = _snow_velocity[i].x * float(value)
				mat.initial_velocity_max = _snow_velocity[i].y * float(value)
			for mat in PINE_MATERIALS:
				mat.set_shader_parameter("wind_strength", 0.35 * float(value))
		"vignette":
			(vignette.material as ShaderMaterial).set_shader_parameter("strength", float(value))
		"brightness":
			environment.tonemap_exposure = float(value)
		"saturation":
			environment.adjustment_saturation = float(value)
		"glow":
			environment.glow_intensity = float(value)
		"fieldOfView":
			$Camera3D.fov = float(value)


func _aurora_material() -> ShaderMaterial:
	return (aurora.mesh as SphereMesh).material


func _apply_fire_sound() -> void:
	fire_sound.volume_db = FIRE_SOUND_DB + linear_to_db(maxf(_fire_sound_level, 0.0001))
	if _fire_sound_level <= 0.0 or not _fire_on:
		fire_sound.stop()
	elif not fire_sound.playing:
		fire_sound.play()
