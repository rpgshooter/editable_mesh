@tool
extends EditorPlugin

var surface: Control
var cam: Camera3D
var node: EditableMesh
var data: EditableMeshData
var failures := 0
var checks := 0


func _ready() -> void:
	await wait(1.0)
	EditorInterface.open_scene_from_path("res://main.tscn")
	await wait(1.0)
	var root := EditorInterface.get_edited_scene_root()
	node = root.get_node("EditableMesh")
	data = node.mesh_data
	var vp := EditorInterface.get_editor_viewport_3d(0)
	cam = vp.get_camera_3d()
	for child in vp.get_parent().get_parent().get_children():
		if child is Control and child.get_signal_connection_list("gui_input").size() > 0:
			surface = child
	check(surface != null, "found viewport input surface")
	EditorInterface.edit_node(node)
	await wait(0.3)

	await test_extrude_undo_redo()
	await test_inset()
	await test_bevel()
	await test_box_select_delete()
	await test_transforms()
	await test_cancel()

	print("EDITOR TEST: %d checks, %d failures" % [checks, failures])
	get_tree().quit(1 if failures > 0 else 0)


func wait(seconds: float) -> void:
	await get_tree().create_timer(seconds).timeout


func check(condition: bool, message: String) -> void:
	checks += 1
	if not condition:
		failures += 1
		print("FAIL: " + message)


func send(event: InputEvent) -> void:
	surface.gui_input.emit(event)


func key(code: Key, unicode := 0, ctrl := false, shift := false, alt := false) -> void:
	for pressed in [true, false]:
		var ev := InputEventKey.new()
		ev.keycode = code
		ev.physical_keycode = code
		ev.unicode = unicode
		ev.pressed = pressed
		ev.ctrl_pressed = ctrl
		ev.shift_pressed = shift
		ev.alt_pressed = alt
		send(ev)


func type_text(text: String) -> void:
	for ch in text:
		var code: Key = KEY_MINUS if ch == "-" else (KEY_PERIOD if ch == "." else (KEY_0 + int(ch)) as Key)
		key(code, ch.unicode_at(0))


func move(pos: Vector2) -> void:
	var ev := InputEventMouseMotion.new()
	ev.position = pos
	ev.global_position = pos
	send(ev)


func button(pos: Vector2, pressed: bool, index := MOUSE_BUTTON_LEFT, shift := false) -> void:
	var ev := InputEventMouseButton.new()
	ev.position = pos
	ev.global_position = pos
	ev.button_index = index
	ev.pressed = pressed
	ev.shift_pressed = shift
	send(ev)


func click(pos: Vector2, shift := false) -> void:
	move(pos)
	button(pos, true, MOUSE_BUTTON_LEFT, shift)
	button(pos, false, MOUSE_BUTTON_LEFT, shift)


func drag(from: Vector2, to: Vector2) -> void:
	move(from)
	button(from, true)
	for i in range(1, 6):
		move(from.lerp(to, i / 5.0))
	button(to, false)


func screen_of_local(p: Vector3) -> Vector2:
	return cam.unproject_position(node.global_transform * p)


func top_face() -> int:
	var best := -1
	var best_y := -INF
	for f in data.get_face_count():
		if data.get_face_normal(f).dot(Vector3.UP) > 0.99 and data.get_face_center(f).y > best_y:
			best_y = data.get_face_center(f).y
			best = f
	return best


func undo() -> void:
	var manager := EditorInterface.get_editor_undo_redo()
	manager.get_history_undo_redo(manager.get_object_history_id(node)).undo()


func redo() -> void:
	var manager := EditorInterface.get_editor_undo_redo()
	manager.get_history_undo_redo(manager.get_object_history_id(node)).redo()


func test_extrude_undo_redo() -> void:
	key(KEY_3)
	var top := top_face()
	var center := screen_of_local(data.get_face_center(top))
	check(Rect2(Vector2.ZERO, surface.size).has_point(center), "top face visible at %s" % center)
	click(center)
	key(KEY_E)
	move(center + Vector2(0, -60))
	move(center + Vector2(0, -120))
	click(center + Vector2(0, -120))
	check(data.get_face_count() == 10, "extrude via E: faces %d" % data.get_face_count())
	check(data.is_closed_manifold(), "extrude result closed")
	check(data.get_face_center(top_face()).y > 0.6, "extruded face moved up: %f" % data.get_face_center(top_face()).y)

	undo()
	check(data.get_face_count() == 6, "undo extrude: faces %d" % data.get_face_count())
	redo()
	check(data.get_face_count() == 10, "redo extrude: faces %d" % data.get_face_count())
	undo()
	await wait(0.1)


func test_inset() -> void:
	var top := top_face()
	var center := screen_of_local(data.get_face_center(top))
	click(center)
	key(KEY_I)
	move(center + Vector2(80, 0))
	click(center + Vector2(80, 0))
	check(data.get_face_count() == 10, "inset via I: faces %d" % data.get_face_count())
	var inner := data.get_face_vertices(top_face())
	var shrunk := true
	for v in inner:
		shrunk = shrunk and absf(data.get_vertex(v).x) < 0.49
	check(shrunk, "inset face is smaller")
	undo()
	check(data.get_face_count() == 6, "undo inset")

	click(center)
	key(KEY_I)
	click(center)
	check(data.get_face_count() == 6, "zero inset is a no-op")
	await wait(0.1)


func test_bevel() -> void:
	key(KEY_2)
	var top := top_face()
	var loop := data.get_face_vertices(top)
	var best_mid := Vector2.ZERO
	var best_depth := INF
	for i in loop.size():
		var mid := (data.get_vertex(loop[i]) + data.get_vertex(loop[(i + 1) % loop.size()])) * 0.5
		var world := node.global_transform * mid
		var depth := cam.global_position.distance_to(world)
		if depth < best_depth:
			best_depth = depth
			best_mid = cam.unproject_position(world)
	click(best_mid)
	key(KEY_B, 0, true)
	move(best_mid + Vector2(40, 0))
	click(best_mid + Vector2(40, 0))
	check(data.get_face_count() == 7, "bevel via Ctrl+B: faces %d" % data.get_face_count())
	check(data.is_closed_manifold(), "bevel result closed")
	undo()
	check(data.get_face_count() == 6, "undo bevel")
	await wait(0.1)


func test_box_select_delete() -> void:
	key(KEY_3)
	var center := screen_of_local(data.get_face_center(top_face()))
	drag(center - Vector2(12, 12), center + Vector2(12, 12))
	key(KEY_X)
	check(data.get_face_count() == 5, "box select + X deletes the top face: faces %d" % data.get_face_count())
	undo()
	check(data.get_face_count() == 6, "undo delete")
	await wait(0.1)


func test_transforms() -> void:
	key(KEY_3)
	var top := top_face()
	var center := screen_of_local(data.get_face_center(top))

	click(center)
	key(KEY_G)
	key(KEY_Y)
	type_text("0.25")
	key(KEY_ENTER)
	check(is_equal_approx(data.get_face_center(top).y, 0.75), "G Y 0.25 moves face to 0.75, got %f" % data.get_face_center(top).y)
	undo()
	check(is_equal_approx(data.get_face_center(top).y, 0.5), "undo move")

	click(center)
	key(KEY_S)
	type_text("0.5")
	key(KEY_ENTER)
	var corner := data.get_vertex(data.get_face_vertices(top)[0])
	check(is_equal_approx(absf(corner.x), 0.25) and is_equal_approx(absf(corner.z), 0.25), "S 0.5 halves the face, corner %s" % corner)
	undo()

	click(center)
	key(KEY_R)
	key(KEY_Z)
	type_text("90")
	key(KEY_ENTER)
	check(absf(data.get_face_normal(top).x) > 0.99, "R Z 90 turns the face, normal %s" % data.get_face_normal(top))
	undo()

	key(KEY_1)
	key(KEY_A)
	move(center)
	key(KEY_G)
	key(KEY_X)
	type_text("-1")
	key(KEY_ENTER)
	var min_x := INF
	for p in data.get_vertices():
		min_x = minf(min_x, p.x)
	check(is_equal_approx(min_x, -1.5), "A then G X -1 moves all vertices, min x %f" % min_x)
	undo()
	key(KEY_A)
	await wait(0.1)


func test_cancel() -> void:
	key(KEY_3)
	var before := data.get_snapshot()
	var top := top_face()
	var center := screen_of_local(data.get_face_center(top))
	click(center)
	key(KEY_E)
	move(center + Vector2(0, -100))
	key(KEY_ESCAPE)
	check(data.get_snapshot() == before, "Esc cancels extrude completely")

	key(KEY_G)
	move(center + Vector2(50, 50))
	button(center + Vector2(50, 50), true, MOUSE_BUTTON_RIGHT)
	check(data.get_snapshot() == before, "RMB cancels move")

	key(KEY_TAB)
	click(center)
	check(data.get_snapshot() == before, "object mode click leaves mesh alone")
	await wait(0.1)
