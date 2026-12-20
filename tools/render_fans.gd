extends SceneTree
## Renders the supporters of tools/paint_fans.py: Idle and Walk only, the two
## clips a crowd uses. Same camera, light and cell as render_sprites.gd.
##   cp tools/render_fans.gd <MetalCleats>/tools/
##   cd <MetalCleats> && godot --headless --import
##   xvfb-run godot --rendering-driver vulkan --script res://tools/render_fans.gd -- /tmp/fans_raw
## Then: python3 tools/pack_sprites.py /tmp/fans_raw tools/sprite_src (in that project),
## and tools/convert_sprites.py for the Vita.

const CHAR_3D := "res://scenes/characters/character_model_3d.tscn"
const SS := 4
const CELL := Vector2i(72, 124)
const PX_PER_M := 50.8
const BASELINE := 111
const PITCH := -20.0
const FRAMES := {&"Idle": 4, &"Walk": 8}

## outfit, hair, beard, hair colour: twelve people, every outfit at least once.
const LOOKS := [
	["fan_shirt", "Hair_Buzzed", false, Color("2b1d12")],
	["fan_shirt", "Hair_Long", false, Color("d9b366")],
	["fan_winter", "Hair_SimpleParted", true, Color("1a120d")],
	["fan_hoodie", "Hair_Long", false, Color("8c4a26")],
	["fan_rain", "Hair_SimpleParted", false, Color("999999")],
	["fan_polo", "Hair_Buzzed", true, Color("4d331f")],
	["fan_away", "Hair_SimpleParted", false, Color("e6cc99")],
	["fan_leather", "Hair_Buzzed", true, Color("bfbfb8")],
	["fan_bomber", "Hair_Buzzed", false, Color("120d0a")],
	["fan_yellow", "Hair_Long", true, Color("402b1a")],
	["fan_winter", "Hair_Long", false, Color("996633")],
	["fan_hoodie", "Hair_Buzzed", false, Color("1a1412")],
	["staff_red", "Hair_SimpleParted", false, Color("4d331f")],
	["staff_navy", "Hair_Buzzed", true, Color("1a120d")],
]

var _vp: SubViewport
var _out := "/tmp/fans_raw"


func _init() -> void:
	process_frame.connect(_run, CONNECT_ONE_SHOT)


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_out = args[0]
	# Optional second argument: only looks whose outfit starts with it (e.g. "staff_").
	var only: String = args[1] if args.size() > 1 else ""
	DirAccess.make_dir_recursive_absolute(_out)
	_setup_viewport()
	var manifest := {"cell": [CELL.x, CELL.y], "ss": SS, "baseline": BASELINE, "body_px": int(round(1.85 * PX_PER_M)), "looks": {}}
	for l: Array in LOOKS:
		if only != "" and not String(l[0]).begins_with(only):
			continue
		var key := "%s_%s_%s_%s" % [l[0], String(l[1]).to_lower(), "b" if l[2] else "n", (l[3] as Color).to_html(false)]
		manifest["looks"][key] = await _render_look(key, l)
		print("rendered ", key)
	var f := FileAccess.open(_out + "/manifest.json", FileAccess.WRITE)
	f.store_string(JSON.stringify(manifest, "\t"))
	f.close()
	print("FANS OK ", manifest["looks"].size())
	quit()


func _setup_viewport() -> void:
	_vp = SubViewport.new()
	_vp.size = CELL * SS
	_vp.transparent_bg = true
	_vp.own_world_3d = true
	_vp.msaa_3d = Viewport.MSAA_4X
	_vp.render_target_update_mode = SubViewport.UPDATE_ALWAYS
	root.add_child(_vp)
	var cam := Camera3D.new()
	cam.projection = Camera3D.PROJECTION_ORTHOGONAL
	cam.size = float(CELL.y) / PX_PER_M
	cam.rotation_degrees = Vector3(PITCH, 0, 0)
	var below_center := (float(BASELINE) - CELL.y * 0.5) / PX_PER_M
	var target := Vector3(0, below_center / cos(deg_to_rad(PITCH)), 0)
	cam.position = target + cam.basis.z * 8.0
	_vp.add_child(cam)
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-45, 30, 0)
	sun.light_energy = 1.0
	sun.light_color = Color(1.0, 0.96, 0.9)
	_vp.add_child(sun)
	var fill := DirectionalLight3D.new()
	fill.rotation_degrees = Vector3(-20, 200, 0)
	fill.light_energy = 0.25
	fill.light_color = Color(0.8, 0.85, 1.0)
	_vp.add_child(fill)
	var env := Environment.new()
	env.background_mode = Environment.BG_CLEAR_COLOR
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color(0.8, 0.82, 0.9)
	env.ambient_light_energy = 0.9
	var we := WorldEnvironment.new()
	we.environment = env
	_vp.add_child(we)


func _render_look(key: String, l: Array) -> Dictionary:
	var m: Node3D = load(CHAR_3D).instantiate()
	_vp.add_child(m)
	m.configure(l[0], l[1], l[2], l[3], 1.0)
	await process_frame
	var ap: AnimationPlayer = m.get_node("AnimationPlayer")
	var clips := {}
	DirAccess.make_dir_recursive_absolute("%s/%s" % [_out, key])
	for clip: StringName in FRAMES:
		if not ap.has_animation(clip):
			continue
		var anim := ap.get_animation(clip)
		var n: int = FRAMES[clip]
		clips[String(clip)] = {"frames": n, "length": anim.length, "loop": anim.loop_mode != Animation.LOOP_NONE}
		ap.play(clip)
		for d in 5:
			m.rotation.y = PI + d * PI * 0.25
			for fi in n:
				ap.seek(anim.length * float(fi) / n, true)
				await process_frame
				await process_frame
				_vp.get_texture().get_image().save_png("%s/%s/%s_%d_%d.png" % [_out, key, clip, d, fi])
	m.free()
	return {"clips": clips}
