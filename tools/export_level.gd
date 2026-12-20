extends SceneTree
## Exports a MetalCleats2 level for the Vita engine.
##   godot --headless --path <MetalCleats2> --script <this file> -- <scene> <out .mcl> <out tex list>
## Writes static geometry per material with the light baked into vertex
## colours (sun + ambient, no shadows), the collision boxes, and the start.

const MAGIC := 0x314C434D  # "MCL1"

var out_batches := {}   # key -> {tex, flags, pos, uv, col}
var textures: Array[String] = []
var extras: Array[Node] = []
var objects: Array[Node] = []
var movables := {}   # id -> {"xf": Transform3D, "batches": {}}
var target := {}     # the batch dictionary _mesh writes into
var frame_inv := Transform3D.IDENTITY   # positions are stored in this frame
var guards: Array[Node] = []
var checkpoints: Array[Node] = []
var level_root: Node
var crowds: Array[Node] = []
var camera_zones: Array[Node] = []
var buildings: Array[Node] = []
var building_id := 0           # 1.. while inside a building's UpperWalls / Roof
var dusk: Node = null          # level 3: the lamps that come on one by one
var shafts: Array = []         # light falling in through a window: four corners each
var sun_dir := Vector3(0.5, 0.7, 0.3).normalized()
var sun_col := Color(1, 0.94, 0.84)
var amb_col := Color(0.62, 0.68, 0.78)

func _init() -> void:
	process_frame.connect(_run, CONNECT_ONE_SHOT)


func _run() -> void:
	var a := OS.get_cmdline_user_args()
	var scene: Node = (load(a[0]) as PackedScene).instantiate()
	root.add_child(scene)
	level_root = scene
	await process_frame
	var sun := scene.find_child("Sun", true, false) as DirectionalLight3D
	if sun:
		sun_dir = sun.global_transform.basis.z.normalized()
		sun_col = sun.light_color
	var stats := {"meshes": 0, "tris": 0, "skipped": 0}
	target = out_batches
	_walk(scene, stats)
	var boxes := _boxes(scene)
	var player := scene.find_child("Player", true, false) as Node3D
	var start := player.global_position if player else Vector3.ZERO
	_write(a[1], boxes, start)
	var f := FileAccess.open(a[2], FileAccess.WRITE)
	for t: String in textures:
		f.store_line(t)
	var looks := {}
	for e: Node in extras:
		looks[String(e.get("look"))] = true
	for g: Node in guards:
		looks[String(g.get("look"))] = true
	for o: Node in objects:
		if o.get("look") != null and String(o.get("look")) != "":
			looks[String(o.get("look"))] = true
	# Floors for the footsteps: "x z width depth kind" per line.
	var sf := FileAccess.open(a[2].get_basename() + ".surf", FileAccess.WRITE)
	if scene.has_meta(&"surfaces"):
		for s: Array in scene.get_meta(&"surfaces"):
			var r: Rect2 = s[0]
			sf.store_line("%f %f %f %f %s" % [r.position.x, r.position.y, r.size.x, r.size.y, s[1]])
	sf.close()
	# Light and air: fog (also the clear colour) and the sky horizon.
	var ef := FileAccess.open(a[2].get_basename() + ".env", FileAccess.WRITE)
	var wes := scene.find_children("*", "WorldEnvironment", true, false)
	if wes.size() > 0:
		var env: Environment = (wes[0] as WorldEnvironment).environment
		ef.store_line("fog %f %f %f" % [env.fog_light_color.r, env.fog_light_color.g, env.fog_light_color.b])
		if env.sky and env.sky.sky_material is ProceduralSkyMaterial:
			var hz := (env.sky.sky_material as ProceduralSkyMaterial).sky_horizon_color
			ef.store_line("horizon %f %f %f" % [hz.r, hz.g, hz.b])
	if dusk:
		ef.store_line("dusk %f %f 0" % [float(dusk.get("start")), float(dusk.get("spread"))])
		var dx := (dusk as Node3D).global_transform
		for l: Array in dusk.get("lamps"):
			var lp: Vector3 = dx * (l[0] as Vector3)
			var lc: Color = l[1]
			ef.store_line("lamp %f %f %f %f %f %f %f %f" % [lp.x, lp.y, lp.z, lc.r, lc.g, lc.b, float(l[2]), float(l[3])])
	# Each shaft: top left, top right (at the window), bottom right, bottom left (on the floor).
	for c: Array in shafts:
		var parts: Array = []
		for v: Vector3 in c:
			parts.append("%f %f %f" % [v.x, v.y, v.z])
		ef.store_line("shaft " + " ".join(parts))
	ef.close()
	for c: Node in crowds:
		for l: String in c.get("looks"):
			looks[l] = true
	# Level 4: Leon with the golden boots on, after the handover.
	if ResourceLoader.exists("res://assets/characters/sprites/leonal_gold_hair_long_b_1f140f.json") and scene.get_script() and "kickoff" in (scene.get_script() as Script).resource_path:
		looks["leonal_gold_hair_long_b_1f140f"] = true
	var lf := FileAccess.open(a[2].get_basename() + ".looks", FileAccess.WRITE)
	for l: String in looks:
		lf.store_line(l)
	print("EXPORT extras=%d guards=%d checkpoints=%d objects=%d movables=%d looks=%d" % [extras.size(), guards.size(), checkpoints.size(), objects.size(), movables.size(), looks.size()])
	print("EXPORT meshes=%d tris=%d batches=%d textures=%d boxes=%d skipped=%d" % [stats.meshes, stats.tris, out_batches.size(), textures.size(), boxes.size(), stats.skipped])
	quit()


const OBJECT_SCRIPTS := ["hiding_spot.gd", "note.gd", "pickup.gd", "disguise_source.gd", "help_quest.gd", "fence_climb.gd", "gate.gd", "barrier_gate.gd", "auto_door.gd", "goal_marker.gd", "trigger.gd", "use_point.gd", "tv_crew.gd"]
## The stands seen from the fixed camera (yaw 45 degrees): fans face this way.
const CAM_RIGHT := Vector3(0.70710678, 0, -0.70710678)
const MOVABLE_CARS := ["ArriveLeonal", "ArriveStaff", "ArriveVan"]


func _walk(n: Node, stats: Dictionary) -> void:
	var sp := (n.get_script() as Script).resource_path.get_file() if n.get_script() else ""
	if sp == "extra.gd":
		extras.append(n)
		return
	if sp == "crowd.gd":
		crowds.append(n)
		return
	if sp == "stand_crowd.gd":
		_stand(n, stats)
		return
	if sp == "camera_zone.gd":
		camera_zones.append(n)
		return
	if sp == "photo_subject.gd" or sp == "mood_zone.gd":
		return
	if sp == "dusk.gd":
		dusk = n
		return
	if sp == "building.gd":
		buildings.append(n)
		var keep := building_id
		for c: Node in n.get_children():
			building_id = buildings.size() if String(c.name) in ["UpperWalls", "Roof"] else keep
			_walk(c, stats)
		building_id = keep
		return
	if sp in OBJECT_SCRIPTS:
		objects.append(n)
		_movable_parts(n, stats)
		# Their own little meshes (a can, a note, the gold ring) are drawn by the engine.
		return
	if String(n.name) in MOVABLE_CARS:
		_movable(String(n.name), n as Node3D, n, stats)
		return
	if n.is_in_group(&"guards") or (n.get_script() and (n.get_script() as Script).resource_path.ends_with("/ai/guard.gd")):
		guards.append(n)
		return
	if n.get_script() and (n.get_script() as Script).resource_path.ends_with("/world/checkpoint.gd"):
		checkpoints.append(n)
	if n is CharacterBody3D or n.is_in_group(&"player"):
		return
	if n is Node3D and not (n as Node3D).visible:
		return
	if _skip(n):
		stats.skipped += 1
		return
	if n is MeshInstance3D:
		var mi := n as MeshInstance3D
		# A shader quad (the god rays through a window) has no colour of its own:
		# exported as geometry it was a solid white plane. Kept as corners instead,
		# for the game to draw as soft light.
		if mi.material_override is ShaderMaterial and (mi.material_override as ShaderMaterial).shader \
				and "god_ray" in (mi.material_override as ShaderMaterial).shader.resource_path and mi.mesh is QuadMesh:
			var qs: Vector2 = (mi.mesh as QuadMesh).size
			var xf := mi.global_transform
			var c: Array = []
			for p: Vector2 in [Vector2(-0.5, 0.5), Vector2(0.5, 0.5), Vector2(0.5, -0.5), Vector2(-0.5, -0.5)]:
				c.append(xf * Vector3(p.x * qs.x, p.y * qs.y, 0))
			shafts.append(c)
			stats.skipped += 1
			return
		if mi.mesh and not (mi.mesh is ImmediateMesh):
			_mesh(mi.mesh, mi.global_transform, mi, stats)
		else:
			stats.skipped += 1
	elif n is Sprite3D:
		_sprite3d(n as Sprite3D, stats)
	elif n is MultiMeshInstance3D:
		var mm := (n as MultiMeshInstance3D).multimesh
		if mm and mm.mesh:
			for i: int in mm.visible_instance_count if mm.visible_instance_count >= 0 else mm.instance_count:
				_mesh(mm.mesh, (n as Node3D).global_transform * mm.get_instance_transform(i), n, stats)
	for c: Node in n.get_children():
		_walk(c, stats)


## The moving parts of gates, the barrier and doors, each in its own frame.
func _movable_parts(n: Node, stats: Dictionary) -> void:
	var sp := (n.get_script() as Script).resource_path.get_file()
	if sp == "gate.gd":
		for c: Node in n.get_children():
			if c is AnimatableBody3D:
				_movable(String(n.name) + "/panel", c as Node3D, c, stats)
	elif sp == "barrier_gate.gd":
		var arm: Node3D = null
		for c: Node in n.get_children():
			if c is Node3D and c.get_class() == "Node3D":
				arm = c
		if arm:
			_movable(String(n.name) + "/arm", arm, arm, stats)
		for c: Node in n.get_children():
			if c is MeshInstance3D:
				_walk_into(c, stats)
	elif sp == "auto_door.gd":
		var i := 0
		for c: Node in n.get_children():
			if c is Node3D and c.get_class() == "Node3D":
				_movable(String(n.name) + "/leaf%d" % i, c as Node3D, c, stats)
				i += 1


func _walk_into(n: Node, stats: Dictionary) -> void:
	if n is MeshInstance3D and (n as MeshInstance3D).mesh:
		_mesh((n as MeshInstance3D).mesh, (n as MeshInstance3D).global_transform, n, stats)
	for c: Node in n.get_children():
		_walk_into(c, stats)


func _movable(id: String, frame: Node3D, root_node: Node, stats: Dictionary) -> void:
	var keep_t := target
	var keep_f := frame_inv
	movables[id] = {"xf": frame.global_transform, "batches": {}}
	target = movables[id].batches
	frame_inv = frame.global_transform.affine_inverse()
	_walk_into(root_node, stats)
	target = keep_t
	frame_inv = keep_f


## A stand full of fans: each a few flat coloured blocks facing the camera
## (legs, shirt, head, hair, sometimes arms up), unlit like the original.
const SKINS := [Color(0.96, 0.8, 0.66), Color(0.85, 0.64, 0.48), Color(0.6, 0.42, 0.3), Color(0.36, 0.24, 0.17)]

func _stand(n: Node, stats: Dictionary) -> void:
	var spots: PackedVector3Array = n.get("spots")
	var shirts: PackedColorArray = n.get("shirts")
	var traits: PackedColorArray = n.get("traits")
	var sizes: PackedFloat32Array = n.get("sizes")
	var xf := (n as Node3D).global_transform
	for i: int in spots.size():
		# Four groups that jump at different moments (flag 64 and the group in bits 12..13).
		var grp := i % 4
		var key := "-1_fans%d" % grp
		if not out_batches.has(key):
			out_batches[key] = {"tex": -1, "flags": 8 | 16 | 64 | (grp << 12), "pos": PackedVector3Array(), "uv": PackedVector2Array(), "col": PackedColorArray()}
		var b: Dictionary = out_batches[key]
		var at := xf * spots[i]
		var k := sizes[i]
		var t := traits[i]
		var skin: Color = SKINS[int(t.b * 3.99)]
		var hair := Color(0.16, 0.11, 0.08) if t.r < 0.6 else Color(0.55, 0.38, 0.2)
		var shirt := shirts[i]
		# [centre x, centre height, half width, half height, colour] in metres, like the shader's shapes.
		var parts := [[0.0, 0.42, 0.15, 0.22, Color(0.16, 0.17, 0.22)], [0.0, 0.94, 0.19, 0.31, shirt],
			[0.0, 1.36, 0.11, 0.11, skin], [0.0, 1.44, 0.11, 0.04, hair]]
		if t.a > 0.6:
			parts.append([-0.21, 1.34, 0.045, 0.17, shirt])
			parts.append([0.21, 1.34, 0.045, 0.17, shirt])
		for pa: Array in parts:
			var cx: float = pa[0] * k
			var cy: float = pa[1] * k
			var hw: float = pa[2] * k
			var hh: float = pa[3] * k
			var c0 := at + CAM_RIGHT * (cx - hw) + Vector3.UP * (cy - hh)
			var c1 := at + CAM_RIGHT * (cx + hw) + Vector3.UP * (cy - hh)
			var c2 := at + CAM_RIGHT * (cx + hw) + Vector3.UP * (cy + hh)
			var c3 := at + CAM_RIGHT * (cx - hw) + Vector3.UP * (cy + hh)
			for q: Vector3 in [c0, c1, c2, c0, c2, c3]:
				b.pos.append(q)
				b.uv.append(Vector2.ZERO)
				b.col.append(pa[4])
	stats.meshes += 1


## Effects and markers the Vita draws its own way (or not at all).
func _skip(n: Node) -> bool:
	var nm := String(n.name)
	if n is GPUParticles3D or n is CPUParticles3D or n is Label3D:
		return true
	for bad: String in ["GroundMist", "Atmosphere", "Goal_", "VisionCone", "EdgeHaze", "Foreground"]:
		if nm.begins_with(bad):
			return true
	return false


## A flat picture standing in the world (signs, posters), unless it turns to
## the camera: those are effects.
func _sprite3d(sp: Sprite3D, stats: Dictionary) -> void:
	if sp.billboard != BaseMaterial3D.BILLBOARD_DISABLED or sp.texture == null:
		stats.skipped += 1
		return
	var tex := sp.texture
	var reg := sp.region_rect if sp.region_enabled else Rect2(Vector2.ZERO, tex.get_size())
	var w := reg.size.x * sp.pixel_size
	var h := reg.size.y * sp.pixel_size
	var o := sp.offset * sp.pixel_size
	var x0 := -w * 0.5 + o.x if sp.centered else o.x
	var y0 := -h * 0.5 + o.y if sp.centered else o.y
	var corners := [Vector3(x0, y0, 0), Vector3(x0 + w, y0, 0), Vector3(x0 + w, y0 + h, 0), Vector3(x0, y0 + h, 0)]
	var ts := tex.get_size()
	var u0 := reg.position.x / ts.x
	var u1 := (reg.position.x + reg.size.x) / ts.x
	var v0 := reg.position.y / ts.y
	var v1 := (reg.position.y + reg.size.y) / ts.y
	if sp.flip_h:
		var t := u0
		u0 = u1
		u1 = t
	var uvs := [Vector2(u0, v1), Vector2(u1, v1), Vector2(u1, v0), Vector2(u0, v0)]
	var xf := sp.global_transform
	var ti := _tex_index(tex.resource_path)
	var key := "%d_%d" % [ti, 1 | 8]
	if not out_batches.has(key):
		out_batches[key] = {"tex": ti, "flags": 1 | 8, "pos": PackedVector3Array(), "uv": PackedVector2Array(), "col": PackedColorArray()}
	var b: Dictionary = out_batches[key]
	for tri: Array in [[0, 1, 2], [0, 2, 3], [0, 2, 1], [0, 3, 2]]:
		for k: int in tri:
			b.pos.append(xf * (corners[k] as Vector3))
			b.uv.append(uvs[k])
			b.col.append(sp.modulate)
	stats.meshes += 1


func _mat_info(m: Material) -> Dictionary:
	var d := {"col": Color.WHITE, "tex": "", "uv": Vector2.ONE, "flags": 0, "emit": 0.0}
	if m is BaseMaterial3D:
		var b := m as BaseMaterial3D
		d.col = b.albedo_color
		if b.albedo_texture:
			d.tex = b.albedo_texture.resource_path
		d.uv = Vector2(b.uv1_scale.x, b.uv1_scale.y)
		if b.transparency == BaseMaterial3D.TRANSPARENCY_ALPHA_SCISSOR:
			d.flags |= 1
		elif b.transparency != BaseMaterial3D.TRANSPARENCY_DISABLED:
			d.flags |= 2
		if b.emission_enabled:
			d.emit = b.emission_energy_multiplier
		if b.shading_mode == BaseMaterial3D.SHADING_MODE_UNSHADED:
			d.flags |= 8
		if b.vertex_color_use_as_albedo:
			d.flags |= 16
	elif m is ShaderMaterial:
		var s := m as ShaderMaterial
		var c: Variant = s.get_shader_parameter("albedo_color")
		if c is Color:
			d.col = c
		var t: Variant = s.get_shader_parameter("albedo_tex")
		if t is Texture2D:
			d.tex = (t as Texture2D).resource_path
		var u: Variant = s.get_shader_parameter("uv_scale")
		if u is Vector3:
			d.uv = Vector2(u.x, u.y)
		if s.get_shader_parameter("alpha_scissor") == true:
			d.flags |= 1
		if s.shader and "cutaway" in s.shader.resource_path:
			d.flags |= 4
	return d


func _tex_index(path: String) -> int:
	if path == "":
		return -1
	var i := textures.find(path)
	if i < 0:
		textures.append(path)
		i = textures.size() - 1
	return i


func _mesh(mesh: Mesh, xf: Transform3D, owner_node: Node, stats: Dictionary) -> void:
	stats.meshes += 1
	var roof := 32 if "roof" in String(owner_node.name).to_lower() else 0
	if building_id > 0:
		roof = 32 | (building_id << 8)
	for s: int in mesh.get_surface_count():
		var arr := mesh.surface_get_arrays(s)
		var mat: Material = (owner_node as GeometryInstance3D).material_override if owner_node is GeometryInstance3D and (owner_node as GeometryInstance3D).material_override else null
		if mat == null and owner_node is MeshInstance3D:
			mat = (owner_node as MeshInstance3D).get_active_material(s)
		if mat == null:
			mat = mesh.surface_get_material(s)
		var info: Dictionary = _mat_info(mat) if mat else _mat_info(StandardMaterial3D.new())
		var ti: int = _tex_index(info.tex)
		var flags: int = info.flags | roof
		var key := "%d_%d" % [ti, flags]
		if not target.has(key):
			target[key] = {"tex": ti, "flags": flags, "pos": PackedVector3Array(), "uv": PackedVector2Array(), "col": PackedColorArray()}
		var b: Dictionary = target[key]
		var verts: PackedVector3Array = arr[Mesh.ARRAY_VERTEX]
		var norms: PackedVector3Array = arr[Mesh.ARRAY_NORMAL] if arr[Mesh.ARRAY_NORMAL] != null else PackedVector3Array()
		var uvs: PackedVector2Array = arr[Mesh.ARRAY_TEX_UV] if arr[Mesh.ARRAY_TEX_UV] != null else PackedVector2Array()
		var cols: PackedColorArray = arr[Mesh.ARRAY_COLOR] if arr[Mesh.ARRAY_COLOR] != null else PackedColorArray()
		var idx: PackedInt32Array = arr[Mesh.ARRAY_INDEX] if arr[Mesh.ARRAY_INDEX] != null else PackedInt32Array()
		var order: PackedInt32Array = idx
		if order.is_empty():
			order.resize(verts.size())
			for i: int in verts.size():
				order[i] = i
		var nb := xf.basis.inverse().transposed()
		# Every triangle gets the same winding: counter clockwise seen from the
		# side its normal points to (OpenGL's front). Godot's own meshes are not
		# all wound the same way (and mirrored pieces flip), so check each one.
		if not norms.is_empty():
			var fixed := PackedInt32Array(order)
			for t: int in range(0, fixed.size() - 2, 3):
				var a := xf * verts[fixed[t]]
				var bb := xf * verts[fixed[t + 1]]
				var cc := xf * verts[fixed[t + 2]]
				var gn := (bb - a).cross(cc - a)
				var vn := nb * (norms[fixed[t]] + norms[fixed[t + 1]] + norms[fixed[t + 2]])
				if gn.dot(vn) < 0.0:
					var tmp := fixed[t + 1]
					fixed[t + 1] = fixed[t + 2]
					fixed[t + 2] = tmp
			order = fixed
		var base: Color = info.col
		for i: int in order.size():
			var v := order[i]
			b.pos.append(frame_inv * (xf * verts[v]))
			var uv: Vector2 = uvs[v] * (info.uv as Vector2) if not uvs.is_empty() else Vector2.ZERO
			b.uv.append(uv)
			var c: Color = base
			if (flags & 16) and not cols.is_empty():
				c = c * cols[v]
			var n: Vector3 = (nb * norms[v]).normalized() if not norms.is_empty() else Vector3.UP
			c = _light(c, n, info.emit, flags)
			b.col.append(c)
		stats.tris += order.size() / 3


func _light(c: Color, n: Vector3, emit: float, flags: int) -> Color:
	if flags & 8 or emit > 0.0:
		return Color(minf(c.r * maxf(1.0, emit), 1.0), minf(c.g * maxf(1.0, emit), 1.0), minf(c.b * maxf(1.0, emit), 1.0), c.a)
	var ndl := maxf(n.dot(sun_dir), 0.0)
	var sky := 0.5 + 0.5 * n.y
	var r := c.r * (amb_col.r * (0.62 + 0.22 * sky) + sun_col.r * 0.72 * ndl)
	var g := c.g * (amb_col.g * (0.62 + 0.22 * sky) + sun_col.g * 0.72 * ndl)
	var bl := c.b * (amb_col.b * (0.62 + 0.22 * sky) + sun_col.b * 0.72 * ndl)
	return Color(minf(r, 1.0), minf(g, 1.0), minf(bl, 1.0), c.a)


func _boxes(scene: Node) -> Array:
	var out := []
	for cs: Node in scene.find_children("*", "CollisionShape3D", true, false):
		var body := cs.get_parent()
		if not (body is StaticBody3D) or cs.disabled:
			continue
		# Gates and the barrier block only while closed: the engine makes those.
		var inside_object := false
		var up := body.get_parent()
		while up:
			if up in objects:
				inside_object = true
			up = up.get_parent()
		if inside_object:
			continue
		var box := (cs as CollisionShape3D).shape as BoxShape3D
		if box == null:
			continue
		var xf := (cs as Node3D).global_transform
		var size := box.size * xf.basis.get_scale()
		var yaw := atan2(xf.basis.x.z, xf.basis.x.x)
		out.append([xf.origin, size, -yaw])
	return out


func _str(f: FileAccess, t: String) -> void:
	var b := t.to_utf8_buffer()
	f.store_32(b.size())
	f.store_buffer(b)


func _batches(f: FileAccess, batches: Dictionary) -> void:
	f.store_32(batches.size())
	for k: String in batches:
		var b: Dictionary = batches[k]
		f.store_32(b.tex & 0xffffffff)
		f.store_32(b.flags)
		var n: int = b.pos.size()
		f.store_32(n)
		for i: int in n:
			var p: Vector3 = b.pos[i]
			f.store_float(p.x); f.store_float(p.y); f.store_float(p.z)
			var uv: Vector2 = b.uv[i]
			f.store_float(uv.x); f.store_float(uv.y)
			var c: Color = b.col[i]
			f.store_8(int(clampf(c.r, 0, 1) * 255.0)); f.store_8(int(clampf(c.g, 0, 1) * 255.0))
			f.store_8(int(clampf(c.b, 0, 1) * 255.0)); f.store_8(int(clampf(c.a, 0, 1) * 255.0))


func _write(path: String, boxes: Array, start: Vector3) -> void:
	var f := FileAccess.open(path, FileAccess.WRITE)
	f.store_32(MAGIC)
	_batches(f, out_batches)
	f.store_32(boxes.size())
	for bx: Array in boxes:
		var o: Vector3 = bx[0]
		var s: Vector3 = bx[1]
		f.store_float(o.x); f.store_float(o.y); f.store_float(o.z)
		f.store_float(s.x); f.store_float(s.y); f.store_float(s.z)
		f.store_float(bx[2])
	f.store_float(start.x); f.store_float(start.y); f.store_float(start.z)
	# Background people: look, where they stand, the route they walk.
	f.store_32(extras.size())
	for e: Node in extras:
		var look := String(e.get("look"))
		f.store_32(look.length())
		f.store_buffer(look.to_ascii_buffer())
		var p := (e as Node3D).global_position
		f.store_float(p.x); f.store_float(p.y); f.store_float(p.z)
		f.store_float((e as Node3D).global_rotation.y)
		f.store_float(float(e.get("speed")))
		f.store_float(float(e.get("wait_time")))
		f.store_float(float(e.get("height_scale")))
		f.store_32((1 if e.get("loop") else 0) | (0 if (e as Node3D).is_visible_in_tree() else 2))
		for c: String in [String(e.get("idle_clip")), String(e.get("walk_clip"))]:
			f.store_32(c.length())
			f.store_buffer(c.to_ascii_buffer())
		var pts: PackedVector3Array = e.get("points")
		f.store_32(pts.size())
		for q: Vector3 in pts:
			f.store_float(q.x); f.store_float(q.y); f.store_float(q.z)
	# Guards: who, where, the route and the senses.
	f.store_32(guards.size())
	for g: Node in guards:
		for t: String in [String(g.get("guard_name")), String(g.get("look"))]:
			f.store_32(t.length())
			f.store_buffer(t.to_ascii_buffer())
		var gp := (g as Node3D).global_position
		f.store_float(gp.x); f.store_float(gp.y); f.store_float(gp.z)
		f.store_float((g as Node3D).global_rotation.y)
		for key: String in ["height_scale", "patrol_wait", "walk_speed", "investigate_speed", "run_speed", "vision_range", "vision_angle_deg", "close_range", "suspicion_rate", "catch_range"]:
			f.store_float(float(g.get(key)))
		f.store_32(1 if g.get("ping_pong") else 0)
		var rt: PackedVector3Array = g.get("route")
		f.store_32(rt.size())
		for q: Vector3 in rt:
			f.store_float(q.x); f.store_float(q.y); f.store_float(q.z)
	# Public ground: there Milan is just a fan.
	var pub: Array = level_root.get_meta(&"public_zones", [])
	f.store_32(pub.size())
	for r: Rect2 in pub:
		f.store_float(r.position.x); f.store_float(r.position.y); f.store_float(r.size.x); f.store_float(r.size.y)
	# Checkpoints: where Milan comes back after being caught.
	f.store_32(checkpoints.size())
	for c: Node in checkpoints:
		var cp := (c as Node3D).global_position
		var size := Vector2(3, 3)
		for cs: Node in c.get_children():
			if cs is CollisionShape3D and (cs as CollisionShape3D).shape is BoxShape3D:
				var bs := ((cs as CollisionShape3D).shape as BoxShape3D).size
				size = Vector2(bs.x, bs.z)
		f.store_float(cp.x); f.store_float(cp.y); f.store_float(cp.z)
		f.store_float((c as Node3D).global_rotation.y)
		f.store_float(size.x); f.store_float(size.y)
	# Things to use, gates and triggers: a type, where, and their settings as text.
	f.store_32(objects.size())
	for o: Node in objects:
		_str(f, (o.get_script() as Script).resource_path.get_file().get_basename())
		_str(f, String(o.name))
		var op := (o as Node3D).global_position
		f.store_float(op.x); f.store_float(op.y); f.store_float(op.z)
		f.store_float((o as Node3D).global_rotation.y)
		var size := Vector3(1.2, 2.0, 1.2)
		for cs: Node in o.get_children():
			if cs is CollisionShape3D and (cs as CollisionShape3D).shape is BoxShape3D:
				size = ((cs as CollisionShape3D).shape as BoxShape3D).size
		f.store_float(size.x); f.store_float(size.y); f.store_float(size.z)
		var props := PackedStringArray()
		for prop: Dictionary in o.get_property_list():
			if prop.usage & PROPERTY_USAGE_SCRIPT_VARIABLE and prop.usage & PROPERTY_USAGE_STORAGE:
				var val: Variant = o.get(prop.name)
				var txt := ""
				if val is Color:
					txt = "%f,%f,%f,%f" % [val.r, val.g, val.b, val.a]
				elif val is Vector3:
					txt = "%f,%f,%f" % [val.x, val.y, val.z]
				else:
					txt = str(val)
				props.append("%s=%s" % [prop.name, txt.replace("\n", "\\n").replace(";", ",")])
		_str(f, ";".join(props))
	# Moving parts: id, frame (basis rows and origin), then batches like the static ones.
	f.store_32(movables.size())
	for id: String in movables:
		var mv: Dictionary = movables[id]
		_str(f, id)
		var xf: Transform3D = mv.xf
		for v: Vector3 in [xf.basis.x, xf.basis.y, xf.basis.z, xf.origin]:
			f.store_float(v.x); f.store_float(v.y); f.store_float(v.z)
		_batches(f, mv.batches)
	# Zones where a disguise or an item lets Milan be: kind, id, rects.
	var zl := []
	for kind: String in ["disguise_zones", "item_zones"]:
		var dz: Dictionary = level_root.get_meta(StringName(kind), {})
		for zid: Variant in dz:
			for r: Rect2 in dz[zid]:
				zl.append([kind, String(zid), r])
	f.store_32(zl.size())
	for z: Array in zl:
		_str(f, z[0]); _str(f, z[1])
		var r: Rect2 = z[2]
		f.store_float(r.position.x); f.store_float(r.position.y); f.store_float(r.size.x); f.store_float(r.size.y)
	# Crowds: looks, then per person two points, speed, phase, facing, look.
	f.store_32(crowds.size())
	for c: Node in crowds:
		var cl: PackedStringArray = c.get("looks")
		f.store_32(cl.size())
		for l: String in cl:
			_str(f, l)
		var cx := (c as Node3D).global_transform
		var fr: PackedVector3Array = c.get("from")
		var to: PackedVector3Array = c.get("to")
		var spd: PackedFloat32Array = c.get("speed")
		var ph: PackedFloat32Array = c.get("phase")
		var fc: PackedFloat32Array = c.get("facing")
		var li: PackedInt32Array = c.get("look_index")
		f.store_32(fr.size())
		for i: int in fr.size():
			var p0 := cx * fr[i]
			var p1 := cx * to[i]
			f.store_float(p0.x); f.store_float(p0.y); f.store_float(p0.z)
			f.store_float(p1.x); f.store_float(p1.y); f.store_float(p1.z)
			f.store_float(spd[i]); f.store_float(ph[i]); f.store_float(fc[i]); f.store_32(li[i])
	# Camera zones (closer indoors, further on the pitch) and buildings (rooms
	# whose upper walls sink while Milan is inside): rectangles on the ground.
	for list: Array in [camera_zones, buildings]:
		f.store_32(list.size())
		for z: Node in list:
			var zr := _area_rect(z)
			f.store_float(zr.position.x); f.store_float(zr.position.y); f.store_float(zr.size.x); f.store_float(zr.size.y)
			f.store_float(float(z.get("distance")) if z.get("distance") != null else 0.0)
	# The names of the background people, in order, so the story can direct them.
	f.store_32(extras.size())
	for e: Node in extras:
		_str(f, String(e.name))


## The ground rectangle an area covers (its box shapes, axis aligned).
func _area_rect(n: Node) -> Rect2:
	var r := Rect2()
	var first := true
	for cs: Node in n.get_children():
		if cs is CollisionShape3D and (cs as CollisionShape3D).shape is BoxShape3D:
			var bs := ((cs as CollisionShape3D).shape as BoxShape3D).size
			var xf := (cs as Node3D).global_transform
			for sx: float in [-0.5, 0.5]:
				for sz: float in [-0.5, 0.5]:
					var p := xf * Vector3(bs.x * sx, 0, bs.z * sz)
					if first:
						r = Rect2(p.x, p.z, 0, 0)
						first = false
					else:
						r = r.expand(Vector2(p.x, p.z))
	return r
