extends SceneTree
## Renders every character look of Level 1 as raw HD2D sprite frames.
##   xvfb-run godot --rendering-driver vulkan --script res://tools/render_sprites.gd -- /tmp/sprites_raw
## Then: python3 tools/pack_sprites.py /tmp/sprites_raw assets/characters/sprites
##
## Needs a GPU (or lavapipe). Run after tools/build_project.gd, which writes the
## level the looks are collected from.

const CHAR_3D := "res://scenes/characters/character_model_3d.tscn"
const LEVELS := ["res://scenes/levels/level_00_parking.tscn", "res://scenes/levels/level_01_training_complex.tscn",
	"res://scenes/levels/level_03_stadium.tscn", "res://scenes/levels/level_04_kickoff.tscn"]
## Final cell is 72 x 116 px, rendered at 4x and reduced by the packer.
const SS := 4
## 13 px under the feet row: toes, soles and outline never get clipped.
const CELL := Vector2i(72, 124)
const PX_PER_M := 50.8         # 1.85 m body = 94 px
const BASELINE := 111          # feet row inside the cell
const PITCH := -20.0

## Frames per clip (sampled evenly over the clip length).
const FRAMES := {
	&"Idle": 4, &"Walk": 8, &"Walk_Formal": 8, &"Walk_Carry": 8, &"Push": 8, &"Jog_Fwd": 6, &"Sprint": 6,
	&"Crouch_Idle": 2, &"ClimbUp": 6, &"Crouch_Fwd": 6, &"Interact": 5, &"PickUp_Table": 6,
	&"Idle_FoldArms": 4, &"Idle_TalkingPhone": 4, &"Idle_Talking": 4, &"Idle_No": 5, &"Yes": 5,
	&"Sitting_Idle": 2, &"Sweep": 8, &"Sweep_Walk": 8,
	&"Idle_LookAround": 8, &"Idle_Watch": 6, &"Idle_Stretch": 8, &"Idle_Yawn": 6,
}
## Synthesised idles for guards (made from Idle plus head / spine offsets and
## arm IK): length in seconds.
const SYNTH_IDLES := {&"Idle_LookAround": 4.0, &"Idle_Watch": 3.0, &"Idle_Stretch": 3.0, &"Idle_Yawn": 2.6}
## Synthesised clips: a real side to side sweep with a broom in the hands.
## Upper body from Push (hands together in front), legs from Idle or Push,
## with a torso twist added on top. The broom is drawn into the sprite.
const SWEEP_LEN := 1.3
const SWEEP_TWIST := 0.42
const PLAYER_CLIPS := [&"ClimbUp", &"Idle", &"Walk", &"Jog_Fwd", &"Sprint", &"Crouch_Idle", &"Crouch_Fwd", &"Interact", &"PickUp_Table", &"Walk_Carry", &"Sitting_Idle"]
## Milan's disguises (Player.DISGUISE_OUTFITS), rendered with his own hair.
const PLAYER_DISGUISES := ["teen_steward", "teen_cleaner", "teen_youth", "teen_groundsman", "teen_mascot"]
const GUARD_CLIPS := [&"Idle", &"Walk", &"Jog_Fwd", &"Sprint", &"Idle_FoldArms", &"Idle_TalkingPhone", &"PickUp_Table", &"Yes", &"Idle_No",
	&"Idle_LookAround", &"Idle_Watch", &"Idle_Stretch", &"Idle_Yawn", &"Idle_Talking"]
const GUARD_OUTFITS := ["steward_light", "security", "head_of_security", "groundskeeper"]

var _vp: SubViewport
var _out := "/tmp/sprites_raw"


func _init() -> void:
	process_frame.connect(_run, CONNECT_ONE_SHOT)


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_out = args[0]
	# Optional second argument: only render looks whose key contains it (e.g. "teen_").
	var only := args[1] if args.size() > 1 else ""
	DirAccess.make_dir_recursive_absolute(_out)
	var looks := {}
	var player: Node = load("res://scenes/player/player.tscn").instantiate()
	var pv := player.get_node("Visual")
	_add_look(looks, pv.get("outfit"), pv.get("hair"), pv.get("beard"), pv.get("hair_color"), PLAYER_CLIPS)
	for o in PLAYER_DISGUISES:
		_add_look(looks, o, pv.get("hair"), pv.get("beard"), pv.get("hair_color"), PLAYER_CLIPS)
	player.free()
	_setup_viewport()
	var manifest := {"cell": [CELL.x, CELL.y], "ss": SS, "baseline": BASELINE, "body_px": int(round(1.85 * PX_PER_M)), "looks": {}}
	for key: String in looks:
		if only != "" and not key.contains(only):
			continue
		var l: Dictionary = looks[key]
		manifest["looks"][key] = await _render_look(key, l)
		print("rendered ", key)
	var f := FileAccess.open(_out + "/manifest.json", FileAccess.WRITE)
	f.store_string(JSON.stringify(manifest, "\t"))
	f.close()
	print("SPRITES OK ", looks.size())
	quit()


func _add_look(looks: Dictionary, outfit: String, hair: String, beard: bool, color: Color, clips: Array) -> void:
	var key := "%s_%s_%s_%s" % [outfit, hair.to_lower(), "b" if beard else "n", color.to_html(false)]
	if not looks.has(key):
		looks[key] = {"outfit": outfit, "hair": hair, "beard": beard, "color": color, "clips": []}
	for c in clips:
		if not looks[key]["clips"].has(c):
			looks[key]["clips"].append(c)


func _collect(n: Node, looks: Dictionary) -> void:
	for c in n.get_children():
		_collect(c, looks)
	var s: Script = n.get_script()
	if s == null:
		return
	if s.resource_path.ends_with("ai/guard.gd"):
		var outfit: String = n.get("outfit")
		if outfit == "":
			outfit = GUARD_OUTFITS[int(n.get("uniform"))]
		_add_look(looks, outfit, n.get("hair"), n.get("beard"), n.get("hair_color"), GUARD_CLIPS)
	elif s.resource_path.ends_with("leonal.gd"):
		_add_look(looks, n.get("outfit"), n.get("hair"), n.get("beard"), n.get("hair_color"),
			[&"Idle", &"Walk", &"Idle_Talking", &"Yes", &"Idle_FoldArms", &"Interact"])
	elif s.resource_path.ends_with("ambient_npc.gd"):
		_add_look(looks, n.get("outfit"), n.get("hair"), n.get("beard"), n.get("hair_color"),
			[&"Idle", n.get("idle_animation"), n.get("walk_animation")])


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
	# Put the feet (origin) on the BASELINE row.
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


func _render_look(key: String, l: Dictionary) -> Dictionary:
	var m: Node3D = load(CHAR_3D).instantiate()
	_vp.add_child(m)
	m.configure(l["outfit"], l["hair"], l["beard"], l["color"], 1.0)
	await process_frame
	var ap: AnimationPlayer = m.get_node("AnimationPlayer")
	if not ap.has_animation(&"ClimbUp"):
		var ual: Node = load("res://assets/characters/animations/UAL2_Standard.glb").instantiate()
		var uap: AnimationPlayer = ual.find_children("*", "AnimationPlayer", true, false)[0]
		var climb: Animation = uap.get_animation(&"ClimbUp_1m").duplicate(true)
		climb.loop_mode = Animation.LOOP_NONE
		# Keep him on the spot: the game lifts the sprite itself.
		for t in climb.get_track_count():
			if climb.track_get_type(t) == Animation.TYPE_POSITION_3D and String(climb.track_get_path(t)).ends_with(":pelvis"):
				var z0: float = climb.track_get_key_value(t, 0).z
				var y0: float = climb.track_get_key_value(t, 0).y
				for k in climb.track_get_key_count(t):
					var v: Vector3 = climb.track_get_key_value(t, k)
					climb.track_set_key_value(t, k, Vector3(v.x, y0, z0))
		ap.get_animation_library(&"").add_animation(&"ClimbUp", climb)
		ual.free()
	var skel: Skeleton3D = m.find_children("*", "Skeleton3D", true, false)[0]
	var rig: SweepRig = null
	for c: StringName in l["clips"]:
		if String(c).begins_with("Sweep") or SYNTH_IDLES.has(c):
			if SYNTH_IDLES.has(c):
				_make_idle(ap, c)
			else:
				_make_sweep(ap, c)
			if rig == null:
				rig = _make_rig(m, skel)
	var clips := {}
	DirAccess.make_dir_recursive_absolute("%s/%s" % [_out, key])
	for clip: StringName in l["clips"]:
		if not ap.has_animation(clip):
			continue
		var anim := ap.get_animation(clip)
		var n: int = FRAMES.get(clip, 4)
		clips[String(clip)] = {"frames": n, "length": anim.length, "loop": anim.loop_mode != Animation.LOOP_NONE}
		ap.play(clip)
		for d in 5:
			m.rotation.y = PI + d * PI * 0.25
			for f in n:
				ap.seek(anim.length * float(f) / n, true)
				if rig:
					var sweeping := String(clip).begins_with("Sweep")
					rig.broom.visible = sweeping
					rig.ik.active = sweeping or (SYNTH_IDLES.has(clip) and clip != &"Idle_LookAround")
					if sweeping:
						_pose_rig(rig, float(f) / n)
					elif SYNTH_IDLES.has(clip):
						_pose_idle(rig, clip, float(f) / n)
				await process_frame
				await process_frame
				var img := _vp.get_texture().get_image()
				img.save_png("%s/%s/%s_%d_%d.png" % [_out, key, clip, d, f])
	m.free()
	return {"clips": clips}


## Smooth 0..1..0 over the clip, holding at the top: for stretch and yawn.
static func _bump(p: float, a := 0.18, b := 0.82) -> float:
	return smoothstep(0.0, a, p) * (1.0 - smoothstep(b, 1.0, p))


## Extra bone rotation for a synthesised idle at phase p (0..1).
static func _idle_offset(clip: StringName, bone: String, p: float) -> Quaternion:
	var q := Quaternion.IDENTITY
	match clip:
		&"Idle_LookAround":
			# Look left, hold, look right, hold.
			var s := sin(TAU * p)
			var yaw := 0.62 * signf(s) * pow(absf(s), 0.45)
			var w := {"Head": 0.55, "neck_01": 0.3, "spine_03": 0.15}.get(bone, 0.0) as float
			q = Quaternion(Vector3.UP, yaw * w)
		&"Idle_Watch":
			var w := {"Head": 0.5, "neck_01": 0.2, "spine_03": 0.1}.get(bone, 0.0) as float
			q = Quaternion(Vector3.RIGHT, 0.55 * w * _bump(p, 0.12, 0.9))
		&"Idle_Stretch":
			var w := {"Head": -0.35, "spine_03": -0.25, "spine_02": -0.15}.get(bone, 0.0) as float
			q = Quaternion(Vector3.RIGHT, 0.6 * w * _bump(p))
		&"Idle_Yawn":
			var w := {"Head": -0.6, "neck_01": -0.25}.get(bone, 0.0) as float
			q = Quaternion(Vector3.RIGHT, 0.6 * w * _bump(p, 0.25, 0.8))
	return q


func _make_idle(ap: AnimationPlayer, clip: StringName) -> void:
	if ap.has_animation(clip):
		return
	var src: Animation = ap.get_animation(&"Idle")
	var length: float = SYNTH_IDLES[clip]
	var a := Animation.new()
	a.length = length
	a.loop_mode = Animation.LOOP_LINEAR
	var steps := 32
	for t in src.get_track_count():
		var typ := src.track_get_type(t)
		if typ != Animation.TYPE_ROTATION_3D and typ != Animation.TYPE_POSITION_3D:
			continue
		var path := src.track_get_path(t)
		var bone := String(path).get_slice(":", 1)
		var nt := a.add_track(typ)
		a.track_set_path(nt, path)
		for i in steps + 1:
			var tt := length * i / steps
			var st := fmod(tt / length * src.length * 2.0, src.length)
			if typ == Animation.TYPE_ROTATION_3D:
				var q: Quaternion = src.rotation_track_interpolate(t, st)
				a.rotation_track_insert_key(nt, tt, q * _idle_offset(clip, bone, tt / length))
			else:
				a.position_track_insert_key(nt, tt, src.position_track_interpolate(t, st))
	ap.get_animation_library(&"").add_animation(clip, a)


## Arm IK targets for the synthesised idles (model space: forward -Z, right +X).
func _pose_idle(r: SweepRig, clip: StringName, p: float) -> void:
	var rest_r := Vector3(0.24, 0.86, -0.02)
	var rest_l := Vector3(-0.24, 0.86, -0.02)
	var tr := rest_r
	var tl := rest_l
	match clip:
		&"Idle_Watch":
			var k := _bump(p, 0.12, 0.9)
			tl = rest_l.lerp(Vector3(-0.06, 1.12, -0.32), k)
			tr = rest_r.lerp(Vector3(0.05, 1.1, -0.3), k * 0.8)
		&"Idle_Stretch":
			var k := _bump(p)
			tr = rest_r.lerp(Vector3(0.2, 2.02, 0.04), k)
			tl = rest_l.lerp(Vector3(-0.2, 2.02, 0.04), k)
		&"Idle_Yawn":
			var k := _bump(p, 0.25, 0.8)
			tr = rest_r.lerp(Vector3(0.04, 1.56, -0.16), k)
	r.targets[0].position = tr
	r.targets[1].position = tl
	r.poles[0].position = Vector3(0.7, 0.9, 0.35)
	r.poles[1].position = Vector3(-0.7, 0.9, 0.35)


func _make_sweep(ap: AnimationPlayer, clip: StringName) -> void:
	if ap.has_animation(clip):
		return
	var src: Animation = ap.get_animation(&"Idle" if clip == &"Sweep" else &"Walk")
	var a := Animation.new()
	a.length = SWEEP_LEN
	a.loop_mode = Animation.LOOP_LINEAR
	var steps := 24
	for t in src.get_track_count():
		var typ := src.track_get_type(t)
		if typ != Animation.TYPE_ROTATION_3D and typ != Animation.TYPE_POSITION_3D:
			continue
		var path := src.track_get_path(t)
		var bone := String(path).get_slice(":", 1)
		var nt := a.add_track(typ)
		a.track_set_path(nt, path)
		for i in steps + 1:
			var tt := SWEEP_LEN * i / steps
			var st := fmod(tt / SWEEP_LEN * src.length, src.length)
			var ph := TAU * tt / SWEEP_LEN
			if typ == Animation.TYPE_ROTATION_3D:
				var q: Quaternion = src.rotation_track_interpolate(t, st)
				var w := {"spine_01": 0.3, "spine_02": 0.35, "spine_03": 0.35}.get(bone, 0.0) as float
				if w > 0.0:
					# The torso turns with the stroke and bows over the broom.
					q = q * Quaternion(Vector3.UP, sin(ph) * SWEEP_TWIST * w) * Quaternion(Vector3.RIGHT, 0.32 * w)
				a.rotation_track_insert_key(nt, tt, q)
			else:
				a.position_track_insert_key(nt, tt, src.position_track_interpolate(t, st))
	ap.get_animation_library(&"").add_animation(clip, a)


## Broom and arm IK for the sweep clips. Model space: forward is -Z, right +X.
class SweepRig:
	var broom: Node3D
	var ik: TwoBoneIK3D
	var targets: Array[Node3D] = []
	var poles: Array[Node3D] = []


func _make_rig(m: Node3D, skel: Skeleton3D) -> SweepRig:
	var r := SweepRig.new()
	r.broom = _make_broom()
	m.add_child(r.broom)
	r.ik = TwoBoneIK3D.new()
	r.ik.setting_count = 2
	skel.add_child(r.ik)
	for i in 2:
		var side := "r" if i == 0 else "l"
		var t := Node3D.new()
		var p := Node3D.new()
		m.add_child(t)
		m.add_child(p)
		r.targets.append(t)
		r.poles.append(p)
		r.ik.set_root_bone_name(i, "upperarm_" + side)
		r.ik.set_middle_bone_name(i, "lowerarm_" + side)
		r.ik.set_end_bone_name(i, "hand_" + side)
		r.ik.set_target_node(i, r.ik.get_path_to(t))
		r.ik.set_pole_node(i, r.ik.get_path_to(p))
	r.ik.active = false
	return r


## Handle runs from the broom head on the floor up past the chest; the right
## hand holds it high, the left hand lower, and the head sweeps an arc.
## The broom head itself is drawn in 3D at runtime (AmbientNPC.sweep_foot),
## because in front views it would fall below the sprite cell.
func _pose_rig(r: SweepRig, phase: float) -> void:
	var ph := TAU * phase
	# Same as AmbientNPC.sweep_foot() (that script needs autoloads, so copied).
	var foot := Vector3(sin(ph) * 0.48, 0.0, -0.92 + absf(sin(ph)) * 0.1)
	var top := Vector3(0.12 + sin(ph) * 0.08, 1.45, -0.02)
	var dir := (top - foot).normalized()
	var at := func(y: float) -> Vector3: return foot + dir * ((y - foot.y) / dir.y)
	r.targets[0].position = at.call(1.02)
	r.targets[1].position = at.call(0.78)
	r.poles[0].position = Vector3(0.65, 0.7, 0.25)
	r.poles[1].position = Vector3(-0.65, 0.6, 0.1)
	var handle := r.broom.get_node("Handle") as MeshInstance3D
	var end := top + dir * 0.05
	var start := foot + dir * 0.45
	(handle.mesh as CylinderMesh).height = start.distance_to(end)
	var x := Vector3.UP.cross(dir).normalized()
	handle.transform = Transform3D(Basis(x, dir, x.cross(dir)), (start + end) * 0.5)
	var head := r.broom.get_node("Head") as Node3D
	# Head square to the handle, bristles leaning against the stroke.
	var hx := Vector3.UP.cross(Vector3(foot.x, 0, foot.z).normalized()).normalized()
	head.transform = Transform3D(Basis(hx, Vector3.UP, hx.cross(Vector3.UP)), foot)
	head.rotate_object_local(Vector3.FORWARD, -cos(ph) * 0.18)
	head.visible = false


func _make_broom() -> Node3D:
	var b := Node3D.new()
	var wood := StandardMaterial3D.new()
	wood.albedo_color = Color(0.62, 0.45, 0.25)
	var head_m := StandardMaterial3D.new()
	head_m.albedo_color = Color(0.7, 0.16, 0.12)
	var bristle := StandardMaterial3D.new()
	bristle.albedo_color = Color(0.86, 0.72, 0.38)
	var handle := MeshInstance3D.new()
	handle.name = "Handle"
	var cm := CylinderMesh.new()
	cm.top_radius = 0.02
	cm.bottom_radius = 0.02
	cm.height = 1.0
	handle.mesh = cm
	handle.material_override = wood
	b.add_child(handle)
	var head := Node3D.new()
	head.name = "Head"
	b.add_child(head)
	var block := MeshInstance3D.new()
	var bm := BoxMesh.new()
	bm.size = Vector3(0.42, 0.06, 0.08)
	block.mesh = bm
	block.position.y = 0.12
	block.material_override = head_m
	head.add_child(block)
	var br := MeshInstance3D.new()
	var bm2 := BoxMesh.new()
	bm2.size = Vector3(0.46, 0.1, 0.07)
	br.mesh = bm2
	br.position.y = 0.05
	br.material_override = bristle
	head.add_child(br)
	return b
