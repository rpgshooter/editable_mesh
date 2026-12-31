extends SceneTree

var failures := 0
var checks := 0


func _init() -> void:
	test_primitives()
	test_extrude_faces()
	test_extrude_edges()
	test_inset()
	test_bevel()
	test_bevel_segments()
	test_loop_cut()
	test_delete_and_flip()
	test_delete_only_faces()
	test_dissolve()
	test_limited_dissolve()
	test_fill()
	test_merge()
	test_split_and_duplicate()
	test_snapshot()
	test_array_mesh()
	test_node()
	test_texture()
	test_mirror()
	test_level_shapes()
	test_bridge()
	test_from_mesh()
	test_bevel_vertices()
	test_bevel_is_round()
	test_merge_onto_others()
	test_change()
	test_knife()
	print("%d checks, %d failures" % [checks, failures])
	quit(1 if failures > 0 else 0)


func check(condition: bool, message: String) -> void:
	checks += 1
	if not condition:
		failures += 1
		push_error("FAIL: " + message)
		print("FAIL: " + message)


func check_counts(data: EditableMeshData, v: int, e: int, f: int, label: String) -> void:
	check(data.get_vertex_count() == v, "%s: expected %d vertices, got %d" % [label, v, data.get_vertex_count()])
	check(data.get_edge_count() == e, "%s: expected %d edges, got %d" % [label, e, data.get_edge_count()])
	check(data.get_face_count() == f, "%s: expected %d faces, got %d" % [label, f, data.get_face_count()])


func check_closed(data: EditableMeshData, label: String) -> void:
	check(data.validate() == "", "%s: validate() -> %s" % [label, data.validate()])
	check(data.is_closed_manifold(), "%s: not a closed manifold" % label)
	var euler := data.get_vertex_count() - data.get_edge_count() + data.get_face_count()
	check(euler == 2, "%s: Euler characteristic %d != 2" % [label, euler])


func check_outward(data: EditableMeshData, label: String) -> void:
	var centroid := Vector3.ZERO
	for p in data.get_vertices():
		centroid += p
	centroid /= maxi(1, data.get_vertex_count())
	for face in data.get_face_count():
		var outward := data.get_face_normal(face).dot(data.get_face_center(face) - centroid)
		if outward <= 0.0:
			check(false, "%s: face %d points inward" % [label, face])
			return
	check(true, label)


func cube() -> EditableMeshData:
	var data := EditableMeshData.new()
	EditableMeshOps.create_cube(data, Vector3.ONE, 0)
	return data


func face_facing(data: EditableMeshData, dir: Vector3) -> int:
	for face in data.get_face_count():
		if data.get_face_normal(face).dot(dir) > 0.99:
			return face
	return -1


func edges_of_face(data: EditableMeshData, face: int) -> PackedInt32Array:
	var loop := data.get_face_vertices(face)
	var pairs := PackedInt32Array()
	for i in loop.size():
		pairs.append(loop[i])
		pairs.append(loop[(i + 1) % loop.size()])
	return pairs


func test_primitives() -> void:
	var data := cube()
	check_counts(data, 8, 12, 6, "cube")
	check_closed(data, "cube")
	check_outward(data, "cube outward")

	EditableMeshOps.create_cube(data, Vector3.ONE, 1)
	check_counts(data, 26, 48, 24, "cube subdiv 1")
	check_closed(data, "cube subdiv 1")

	EditableMeshOps.create_cylinder(data, 0.5, 1.0, 16, true)
	check_counts(data, 32, 48, 18, "cylinder")
	check_closed(data, "cylinder")
	check_outward(data, "cylinder outward")

	EditableMeshOps.create_uv_sphere(data, 0.5, 8, 16)
	check_counts(data, 114, 240, 128, "sphere")
	check_closed(data, "sphere")
	check_outward(data, "sphere outward")

	EditableMeshOps.create_plane(data, Vector2(2, 2), 1)
	check_counts(data, 9, 12, 4, "plane")
	check(not data.is_closed_manifold(), "plane should be open")
	check(data.get_face_normal(0).dot(Vector3.UP) > 0.99, "plane faces +Y")


func test_extrude_faces() -> void:
	var data := cube()
	var top := face_facing(data, Vector3.UP)
	var result := EditableMeshOps.extrude_faces(data, PackedInt32Array([top]), 0.5)
	check(result == PackedInt32Array([top]), "extrude returns the extruded face")
	check_counts(data, 12, 20, 10, "extrude top")
	check_closed(data, "extrude top")
	check(is_equal_approx(data.get_face_center(top).y, 1.0), "extruded face moved to y=1, got %f" % data.get_face_center(top).y)
	check_outward(data, "extrude top outward")

	EditableMeshOps.create_cube(data, Vector3.ONE, 1)
	var tops := PackedInt32Array()
	for face in data.get_face_count():
		if data.get_face_normal(face).dot(Vector3.UP) > 0.99 and data.get_face_center(face).x < 0.0:
			tops.append(face)
	check(tops.size() == 2, "found two top-left faces")
	EditableMeshOps.extrude_faces(data, tops, 0.25)
	check_counts(data, 32, 60, 30, "region extrude")
	check_closed(data, "region extrude")


func test_extrude_edges() -> void:
	var data := EditableMeshData.new()
	EditableMeshOps.create_plane(data, Vector2(2, 2), 0)
	var loop := data.get_face_vertices(0)
	var new_edges := EditableMeshOps.extrude_edges(data, PackedInt32Array([loop[0], loop[1]]), Vector3(0, 1, 0))
	check(new_edges.size() == 2, "extrude_edges returns one new edge")
	check_counts(data, 6, 7, 2, "extrude plane edge")
	check(data.validate() == "", "extrude edge valid")
	var shared_ok := false
	var f0 := data.get_face_vertices(0)
	var f1 := data.get_face_vertices(1)
	for i in f0.size():
		for j in f1.size():
			if f0[i] == f1[(j + 1) % f1.size()] and f0[(i + 1) % f0.size()] == f1[j]:
				shared_ok = true
	check(shared_ok, "extruded edge quad winds opposite to its neighbor")

	var cube_data := cube()
	var before := cube_data.get_face_count()
	EditableMeshOps.extrude_edges(cube_data, PackedInt32Array([0, 1]), Vector3.UP)
	check(cube_data.get_face_count() == before, "extrude_edges skips manifold edges")


func test_inset() -> void:
	var data := cube()
	var top := face_facing(data, Vector3.UP)
	EditableMeshOps.inset_faces(data, PackedInt32Array([top]), 0.1, 0.0, false)
	check_counts(data, 12, 20, 10, "inset top")
	check_closed(data, "inset top")
	var loop := data.get_face_vertices(top)
	for v in loop:
		var p := data.get_vertex(v)
		check(is_equal_approx(absf(p.x), 0.4) and is_equal_approx(absf(p.z), 0.4), "inset corner at 0.4, got %s" % p)

	data = cube()
	top = face_facing(data, Vector3.UP)
	EditableMeshOps.inset_faces(data, PackedInt32Array([top]), 0.1, -0.2, false)
	check(is_equal_approx(data.get_face_center(top).y, 0.3), "inset depth moves face down to 0.3, got %f" % data.get_face_center(top).y)
	check_closed(data, "inset with depth")

	EditableMeshOps.create_cube(data, Vector3.ONE, 1)
	var tops := PackedInt32Array()
	for face in data.get_face_count():
		if data.get_face_normal(face).dot(Vector3.UP) > 0.99:
			tops.append(face)
	var region := EditableMeshData.new()
	region.set_snapshot(data.get_snapshot())
	EditableMeshOps.inset_faces(region, tops, 0.1, 0.0, false)
	check_counts(region, 34, 64, 32, "region inset")
	check_closed(region, "region inset")

	EditableMeshOps.inset_faces(data, tops, 0.05, 0.0, true)
	check_counts(data, 42, 80, 40, "individual inset")
	check_closed(data, "individual inset")


func test_bevel() -> void:
	var data := cube()
	var top := face_facing(data, Vector3.UP)
	var loop := data.get_face_vertices(top)
	var chamfers := EditableMeshOps.bevel_edges(data, PackedInt32Array([loop[0], loop[1]]), 0.1)
	check(chamfers.size() == 1, "one chamfer face")
	check_counts(data, 10, 15, 7, "bevel one edge")
	check_closed(data, "bevel one edge")
	check_outward(data, "bevel one edge outward")
	var chamfer_normal := data.get_face_normal(chamfers[0])
	check(is_equal_approx(chamfer_normal.dot(Vector3.UP), sqrt(0.5)), "chamfer at 45 degrees, normal %s" % chamfer_normal)
	for p in data.get_vertices():
		check(is_equal_approx(maxf(absf(p.x), maxf(absf(p.y), absf(p.z))), 0.5), "bevel vertex on cube surface: %s" % p)

	data = cube()
	top = face_facing(data, Vector3.UP)
	loop = data.get_face_vertices(top)
	EditableMeshOps.bevel_edges(data, PackedInt32Array([loop[0], loop[1], loop[1], loop[2]]), 0.1)
	check_counts(data, 11, 17, 8, "bevel two edges")
	check_closed(data, "bevel two edges")
	check_outward(data, "bevel two edges outward")

	data = cube()
	top = face_facing(data, Vector3.UP)
	EditableMeshOps.bevel_edges(data, edges_of_face(data, top), 0.1)
	check_counts(data, 12, 20, 10, "bevel top loop")
	check_closed(data, "bevel top loop")
	check_outward(data, "bevel top loop outward")

	data = cube()
	var chamfer_all := EditableMeshOps.bevel_edges(data, data.get_edges(), 0.1)
	check(chamfer_all.size() == 12, "12 chamfer faces")
	check_counts(data, 24, 48, 26, "bevel all edges")
	check_closed(data, "bevel all edges")
	check_outward(data, "bevel all edges outward")

	EditableMeshOps.create_cube(data, Vector3.ONE, 1)
	var inner_edge := PackedInt32Array()
	var edges := data.get_edges()
	for i in range(0, edges.size(), 2):
		var a := data.get_vertex(edges[i])
		var b := data.get_vertex(edges[i + 1])
		if a.is_equal_approx(Vector3(0, 0.5, 0)) and is_equal_approx(b.y, 0.5) or b.is_equal_approx(Vector3(0, 0.5, 0)) and is_equal_approx(a.y, 0.5):
			inner_edge = PackedInt32Array([edges[i], edges[i + 1]])
			break
	check(inner_edge.size() == 2, "found top center edge")
	EditableMeshOps.bevel_edges(data, inner_edge, 0.05)
	check_counts(data, 30, 55, 27, "bevel m=4 edge")
	check_closed(data, "bevel m=4 edge")

	EditableMeshOps.create_plane(data, Vector2(2, 2), 0)
	loop = data.get_face_vertices(0)
	var skipped := EditableMeshOps.bevel_edges(data, PackedInt32Array([loop[0], loop[1]]), 0.1)
	check(skipped.size() == 0, "bevel on open edge is skipped")
	check_counts(data, 4, 4, 1, "plane untouched by bevel")


func test_bevel_segments() -> void:
	var data := cube()
	var top := face_facing(data, Vector3.UP)
	var loop := data.get_face_vertices(top)
	var a := data.get_vertex(loop[0])
	var b := data.get_vertex(loop[1])
	var strip := EditableMeshOps.bevel_edges(data, PackedInt32Array([loop[0], loop[1]]), 0.2, 4)
	check(strip.size() == 4, "four strip faces, got %d" % strip.size())
	check_counts(data, 16, 24, 10, "bevel one edge 4 segments")
	check_closed(data, "bevel one edge 4 segments")
	check_outward(data, "bevel one edge 4 segments outward")
	var axis := (b - a).normalized()
	var mid := (a + b) * 0.5
	var side := Vector3(mid.x, 0, mid.z)
	side = side - axis * side.dot(axis)
	side = side.normalized()
	var center := mid - Vector3.UP * 0.2 - side * 0.2
	var on_arc := 0
	for p in data.get_vertices():
		var rel := p - center
		rel -= axis * rel.dot(axis)
		if rel.dot(Vector3.UP) > 1e-4 and rel.dot(side) > 1e-4:
			on_arc += 1
			check(is_equal_approx(rel.length(), 0.2), "profile vertex %s is %f from the arc center" % [p, rel.length()])
	check(on_arc == 6, "six interior profile vertices, got %d" % on_arc)

	data = cube()
	top = face_facing(data, Vector3.UP)
	EditableMeshOps.bevel_edges(data, edges_of_face(data, top), 0.1, 3)
	check_counts(data, 20, 36, 18, "bevel top loop 3 segments")
	check_closed(data, "bevel top loop 3 segments")
	check_outward(data, "bevel top loop 3 segments outward")

	data = cube()
	EditableMeshOps.bevel_edges(data, data.get_edges(), 0.1, 2)
	check_counts(data, 56, 132, 78, "bevel all edges 2 segments")
	check_closed(data, "bevel all edges 2 segments")
	check_outward(data, "bevel all edges 2 segments outward")

	EditableMeshOps.create_cube(data, Vector3.ONE, 1)
	var edges := data.get_edges()
	for i in range(0, edges.size(), 2):
		if data.get_vertex(edges[i]).is_equal_approx(Vector3(0, 0.5, 0)) or data.get_vertex(edges[i + 1]).is_equal_approx(Vector3(0, 0.5, 0)):
			var other := data.get_vertex(edges[i + 1]) if data.get_vertex(edges[i]).is_equal_approx(Vector3(0, 0.5, 0)) else data.get_vertex(edges[i])
			if is_equal_approx(other.y, 0.5):
				EditableMeshOps.bevel_edges(data, PackedInt32Array([edges[i], edges[i + 1]]), 0.05, 3)
				break
	check_closed(data, "bevel m=4 edge 3 segments")


func edge_where(data: EditableMeshData, condition: Callable) -> PackedInt32Array:
	var edges := data.get_edges()
	for i in range(0, edges.size(), 2):
		if condition.call(data.get_vertex(edges[i]), data.get_vertex(edges[i + 1])):
			return PackedInt32Array([edges[i], edges[i + 1]])
	return PackedInt32Array()


func test_loop_cut() -> void:
	var data := cube()
	var top := face_facing(data, Vector3.UP)
	var loop := data.get_face_vertices(top)
	var new_edges := EditableMeshOps.loop_cut(data, loop[0], loop[1], 1, 0.0)
	check(new_edges.size() == 8, "loop cut returns 4 new edges, got %d" % (new_edges.size() / 2))
	check_counts(data, 12, 20, 10, "loop cut cube")
	check_closed(data, "loop cut cube")
	check_outward(data, "loop cut cube outward")

	data = cube()
	top = face_facing(data, Vector3.UP)
	loop = data.get_face_vertices(top)
	EditableMeshOps.loop_cut(data, loop[0], loop[1], 3, 0.0)
	check_counts(data, 20, 36, 18, "loop cut cube 3 cuts")
	check_closed(data, "loop cut cube 3 cuts")

	data = cube()
	top = face_facing(data, Vector3.UP)
	loop = data.get_face_vertices(top)
	var a := data.get_vertex(loop[0])
	var b := data.get_vertex(loop[1])
	var before := data.get_vertex_count()
	EditableMeshOps.loop_cut(data, loop[0], loop[1], 1, 0.5)
	var expected := a.lerp(b, 0.75)
	var axis := (b - a).normalized()
	for v in range(before, data.get_vertex_count()):
		var offset := (data.get_vertex(v) - expected).dot(axis)
		check(absf(offset) < 1e-4, "slid cut vertex %d lies on the 0.75 plane (off by %f)" % [v, offset])
	check_closed(data, "loop cut slide")

	EditableMeshOps.create_cylinder(data, 0.5, 1.0, 8, true)
	var side := edge_where(data, func(p, q): return absf(p.y - q.y) > 0.5)
	EditableMeshOps.loop_cut(data, side[0], side[1], 1, 0.0)
	check_counts(data, 24, 40, 18, "loop cut cylinder side")
	check_closed(data, "loop cut cylinder side")
	check_outward(data, "loop cut cylinder side outward")

	EditableMeshOps.create_cylinder(data, 0.5, 1.0, 8, true)
	var rim := edge_where(data, func(p, q): return p.y > 0.4 and q.y > 0.4)
	EditableMeshOps.loop_cut(data, rim[0], rim[1], 1, 0.0)
	check_counts(data, 18, 27, 11, "loop cut cylinder rim")
	check_closed(data, "loop cut cylinder rim")

	EditableMeshOps.create_plane(data, Vector2(2, 2), 1)
	var inner := edge_where(data, func(p, q): return p.is_zero_approx() or q.is_zero_approx())
	EditableMeshOps.loop_cut(data, inner[0], inner[1], 1, 0.0)
	check_counts(data, 12, 17, 6, "loop cut open plane")
	check(data.validate() == "", "loop cut open plane valid")

	EditableMeshOps.create_uv_sphere(data, 0.5, 4, 8)
	var pole_edge := edge_where(data, func(p, q): return p.is_equal_approx(Vector3(0, 0.5, 0)) or q.is_equal_approx(Vector3(0, 0.5, 0)))
	var faces_before := data.get_face_count()
	check(EditableMeshOps.loop_cut(data, pole_edge[0], pole_edge[1], 1, 0.0).size() == 0, "no cut through triangle-only faces")
	check(data.get_face_count() == faces_before, "mesh untouched when there is no ring")


func test_delete_and_flip() -> void:
	var data := cube()
	var top := face_facing(data, Vector3.UP)
	EditableMeshOps.delete_faces(data, PackedInt32Array([top]))
	check_counts(data, 8, 12, 5, "delete top face")
	check(not data.is_closed_manifold(), "open after delete")

	data = cube()
	EditableMeshOps.delete_vertices(data, PackedInt32Array([0]))
	check_counts(data, 7, 9, 3, "delete vertex")

	data = cube()
	var loop := data.get_face_vertices(face_facing(data, Vector3.UP))
	EditableMeshOps.delete_edges(data, PackedInt32Array([loop[0], loop[1]]))
	check(data.get_face_count() == 4, "delete edge removes its two faces")

	data = cube()
	top = face_facing(data, Vector3.UP)
	EditableMeshOps.flip_faces(data, PackedInt32Array([top]))
	check(data.get_face_normal(top).dot(Vector3.DOWN) > 0.99, "flipped face points down")
	check(not data.is_closed_manifold(), "one flipped face breaks consistent winding")
	EditableMeshOps.flip_faces(data, PackedInt32Array(range(data.get_face_count())))
	EditableMeshOps.flip_faces(data, PackedInt32Array(range(data.get_face_count())))
	EditableMeshOps.flip_faces(data, PackedInt32Array([top]))
	check(data.is_closed_manifold(), "flipping back restores winding")


func top_verts(data: EditableMeshData) -> PackedInt32Array:
	var out := PackedInt32Array()
	for v in data.get_vertex_count():
		if data.get_vertex(v).y > 0.4:
			out.append(v)
	return out


func test_delete_only_faces() -> void:
	var data := cube()
	EditableMeshOps.delete_only_faces(data, PackedInt32Array([face_facing(data, Vector3.UP)]))
	check_counts(data, 8, 12, 5, "delete only faces keeps the vertices")
	check(data.validate() == "", "delete only faces valid")


func test_dissolve() -> void:
	var data := EditableMeshData.new()
	EditableMeshOps.create_cube(data, Vector3.ONE, 1)
	var tops := PackedInt32Array()
	for face in data.get_face_count():
		if data.get_face_normal(face).dot(Vector3.UP) > 0.99:
			tops.append(face)
	var merged := EditableMeshOps.dissolve_faces(data, tops)
	check(merged.size() == 1, "dissolve faces returns one face, got %d" % merged.size())
	check_counts(data, 25, 44, 21, "dissolve top region")
	check_closed(data, "dissolve top region")
	check(data.get_face_vertices(merged[0]).size() == 8, "merged top is an 8-gon (side midpoints stay)")

	EditableMeshOps.create_cube(data, Vector3.ONE, 1)
	var center := -1
	for v in data.get_vertex_count():
		if data.get_vertex(v).is_equal_approx(Vector3(0, 0.5, 0)):
			center = v
	var spokes := PackedInt32Array()
	var edges := data.get_edges()
	for i in range(0, edges.size(), 2):
		if edges[i] == center or edges[i + 1] == center:
			spokes.append(edges[i])
			spokes.append(edges[i + 1])
	check(spokes.size() == 8, "four spokes around the top centre")
	EditableMeshOps.dissolve_edges(data, spokes)
	check_counts(data, 25, 44, 21, "dissolve spokes")
	check_closed(data, "dissolve spokes")

	data = cube()
	var loop := data.get_face_vertices(face_facing(data, Vector3.UP))
	merged = EditableMeshOps.dissolve_edges(data, PackedInt32Array([loop[0], loop[1]]))
	check(merged.size() == 1, "dissolve one cube edge merges two faces")
	check_counts(data, 6, 9, 5, "dissolve cube edge drops the two 2-valence corners")
	check_closed(data, "dissolve cube edge")

	EditableMeshOps.create_cube(data, Vector3.ONE, 1)
	merged = EditableMeshOps.dissolve_vertices(data, PackedInt32Array([center]))
	check(merged.size() == 1, "dissolve vertex merges its fan")
	check_counts(data, 25, 44, 21, "dissolve top centre vertex")
	check_closed(data, "dissolve top centre vertex")

	data = cube()
	merged = EditableMeshOps.dissolve_vertices(data, PackedInt32Array([0]))
	check_counts(data, 7, 9, 4, "dissolve cube corner")
	check_closed(data, "dissolve cube corner")
	check(data.get_face_vertices(merged[0]).size() == 6, "corner fan became a hexagon")

	data = cube()
	var before := data.get_snapshot()
	check(EditableMeshOps.dissolve_faces(data, PackedInt32Array([0, 1, 2, 3, 4, 5])).size() == 0, "dissolving every face is refused")
	check(data.get_snapshot() == before, "mesh untouched after refused dissolve")


func test_limited_dissolve() -> void:
	var data := EditableMeshData.new()
	EditableMeshOps.create_cube(data, Vector3.ONE, 2)
	var result := EditableMeshOps.limited_dissolve(data, 5.0)
	check(result.size() == 6, "limited dissolve on a subdivided cube leaves 6 faces, got %d" % result.size())
	check_counts(data, 8, 12, 6, "limited dissolve back to a plain cube")
	check_closed(data, "limited dissolve")
	check_outward(data, "limited dissolve outward")

	EditableMeshOps.create_cylinder(data, 0.5, 1.0, 16, true)
	EditableMeshOps.limited_dissolve(data, 5.0)
	check_counts(data, 32, 48, 18, "limited dissolve keeps a curved cylinder")
	check_closed(data, "limited dissolve cylinder")


func test_fill() -> void:
	var data := cube()
	EditableMeshOps.delete_faces(data, PackedInt32Array([face_facing(data, Vector3.UP)]))
	var face := EditableMeshOps.fill_vertices(data, top_verts(data))
	check(face >= 0, "fill closes the hole")
	check_counts(data, 8, 12, 6, "fill restores the cube")
	check_closed(data, "fill restores the cube")
	check_outward(data, "filled face winds with its neighbours")
	check(EditableMeshOps.fill_vertices(data, top_verts(data)) == -1, "refuses to fill an existing face")

	data = cube()
	EditableMeshOps.delete_only_faces(data, PackedInt32Array(range(6)))
	check_counts(data, 8, 0, 0, "only loose vertices left")
	face = EditableMeshOps.fill_vertices(data, PackedInt32Array([0, 1, 2]), Vector3(1, 0, 0))
	check(face == 0 and data.get_face_count() == 1, "fill from loose vertices")
	check(data.get_face_normal(0).dot(Vector3(1, 0, 0)) > 0.9, "loose fill faces the requested direction")

	data = cube()
	var top := face_facing(data, Vector3.UP)
	var loop := data.get_face_vertices(top)
	EditableMeshOps.delete_faces(data, PackedInt32Array([top]))
	var quad := PackedInt32Array([loop[0], loop[1], loop[2], loop[3]])
	face = EditableMeshOps.fill_vertices(data, quad)
	check(face >= 0 and data.get_face_vertices(face).size() == 4, "fill from the boundary loop is a quad")
	check_closed(data, "boundary fill closed")


func test_merge() -> void:
	var data := cube()
	var removed := EditableMeshOps.merge_vertices(data, top_verts(data), 0)
	check(removed == 3, "merge at centre removes three vertices, got %d" % removed)
	check_counts(data, 5, 8, 5, "cube top merged into a pyramid")
	check_closed(data, "pyramid")
	var apex := -1
	for v in data.get_vertex_count():
		if data.get_vertex(v).y > 0.4:
			apex = v
	check(apex >= 0 and data.get_vertex(apex).is_equal_approx(Vector3(0, 0.5, 0)), "apex at the centre of the old top")

	data = cube()
	var first := top_verts(data)
	var target := data.get_vertex(first[0])
	EditableMeshOps.merge_vertices(data, first, 1)
	var found := false
	for v in data.get_vertex_count():
		found = found or data.get_vertex(v).is_equal_approx(target)
	check(found, "merge at first keeps the first vertex position")

	data = cube()
	var loop := data.get_face_vertices(face_facing(data, Vector3.UP))
	removed = EditableMeshOps.merge_vertices(data, PackedInt32Array([loop[0], loop[1]]), 3)
	check(removed == 1, "collapse removes one vertex")
	check_counts(data, 7, 11, 6, "edge collapse")
	check_closed(data, "edge collapse")

	data = cube()
	EditableMeshOps.duplicate_faces(data, PackedInt32Array([face_facing(data, Vector3.UP)]))
	check_counts(data, 12, 16, 7, "duplicated face in place")
	removed = EditableMeshOps.merge_by_distance(data, PackedInt32Array(), 0.0001)
	check(removed == 4, "merge by distance removes the four doubled vertices, got %d" % removed)
	check_counts(data, 8, 12, 6, "doubled face removed")
	check_closed(data, "merge by distance")


func test_split_and_duplicate() -> void:
	var data := cube()
	var top := face_facing(data, Vector3.UP)
	EditableMeshOps.split_faces(data, PackedInt32Array([top]))
	check_counts(data, 12, 16, 6, "split top face")
	check(not data.is_closed_manifold(), "split opens the mesh")
	check(data.validate() == "", "split valid")
	check(EditableMeshOps.get_boundary_edges(data, PackedInt32Array()).size() == 16, "eight open edges after the split")
	check(EditableMeshOps.get_non_manifold_edges(data).size() == 16, "non-manifold query matches")
	check(EditableMeshOps.get_boundary_edges(data, PackedInt32Array([top])).size() == 8, "a face's boundary is its four edges")

	data = cube()
	var copies := EditableMeshOps.duplicate_faces(data, PackedInt32Array([0, 1]))
	check(copies.size() == 2 and copies[0] == 6, "duplicate returns the new faces")
	check(data.validate() == "", "duplicate valid")


func test_snapshot() -> void:
	var data := cube()
	EditableMeshOps.bevel_edges(data, data.get_edges(), 0.1)
	EditableMeshOps.set_face_material(data, PackedInt32Array([0, 3]), 2)
	var copy := EditableMeshData.new()
	copy.set_snapshot(data.get_snapshot())
	check(copy.get_snapshot() == data.get_snapshot(), "snapshot round trip")
	check(copy.get_face_material(3) == 2, "material survives snapshot")

	var path := "user://test_snapshot.tres"
	check(ResourceSaver.save(data, path) == OK, "save .tres")
	var loaded := ResourceLoader.load(path, "", ResourceLoader.CACHE_MODE_IGNORE) as EditableMeshData
	check(loaded != null and loaded.get_snapshot() == data.get_snapshot(), "resource save/load round trip")
	DirAccess.remove_absolute(ProjectSettings.globalize_path(path))

	var broken := EditableMeshData.new()
	broken.set_snapshot({"vertices": PackedVector3Array([Vector3.ZERO]), "face_sizes": PackedInt32Array([3]), "face_indices": PackedInt32Array([0, 1, 2])})
	check(broken.get_face_count() == 0, "invalid snapshot rejected")


func test_array_mesh() -> void:
	var data := cube()
	EditableMeshOps.bevel_edges(data, data.get_edges(), 0.1)
	var mesh := data.build_array_mesh(1.0, 0.0, [])
	check(mesh.get_surface_count() == 1, "one surface")
	var arrays := mesh.surface_get_arrays(0)
	var positions: PackedVector3Array = arrays[Mesh.ARRAY_VERTEX]
	var normals: PackedVector3Array = arrays[Mesh.ARRAY_NORMAL]
	check(positions.size() == 44 * 3, "triangle count, got %d vertices" % positions.size())
	var wrong := 0
	for i in range(0, positions.size(), 3):
		var geometric := (positions[i + 1] - positions[i]).cross(positions[i + 2] - positions[i])
		if geometric.dot(normals[i]) >= 0.0:
			wrong += 1
	check(wrong == 0, "all triangles clockwise relative to their normals (%d wrong)" % wrong)

	var smooth := data.build_array_mesh(1.0, 60.0, [])
	var smooth_normals: PackedVector3Array = smooth.surface_get_arrays(0)[Mesh.ARRAY_NORMAL]
	var differs := false
	for i in normals.size():
		if not normals[i].is_equal_approx(smooth_normals[i]):
			differs = true
			break
	check(differs, "smooth angle changes normals")

	var red := StandardMaterial3D.new()
	var blue := StandardMaterial3D.new()
	EditableMeshOps.set_face_material(data, PackedInt32Array([0, 1]), 1)
	var multi := data.build_array_mesh(1.0, 0.0, [red, blue])
	check(multi.get_surface_count() == 2, "two surfaces for two material slots")
	check(multi.surface_get_material(0) == red and multi.surface_get_material(1) == blue, "slot materials assigned")


func test_node() -> void:
	var node := EditableMesh.new()
	check(node.mesh_data == null, "no data outside the editor")
	var data := cube()
	node.mesh_data = data
	check(node.mesh is ArrayMesh and node.mesh.get_surface_count() == 1, "node builds its mesh")
	var top := face_facing(data, Vector3.UP)
	EditableMeshOps.extrude_faces(data, PackedInt32Array([top]), 1.0)
	check(is_equal_approx(node.mesh.get_aabb().size.y, 2.0), "node rebuilds when data changes")
	var baked := node.bake()
	check(baked != node.mesh and baked.get_surface_count() == 1, "bake returns an independent mesh")
	var found_mesh_prop := false
	for prop in node.get_property_list():
		if prop.name == "mesh" and prop.usage & PROPERTY_USAGE_STORAGE:
			found_mesh_prop = true
	check(not found_mesh_prop, "generated mesh is not saved")
	node.free()


func face_uvs(data: EditableMeshData, face: int, uv_scale := 1.0) -> Dictionary:
	var single := EditableMeshData.new()
	single.set_snapshot(data.get_snapshot())
	var others := PackedInt32Array()
	for other in data.get_face_count():
		if other != face:
			others.append(other)
	EditableMeshOps.delete_faces(single, others)
	var arrays := single.build_array_mesh(uv_scale).surface_get_arrays(0)
	var uvs := {}
	for index in arrays[Mesh.ARRAY_VERTEX].size():
		uvs[arrays[Mesh.ARRAY_VERTEX][index].snappedf(0.001)] = arrays[Mesh.ARRAY_TEX_UV][index]
	return uvs


func test_texture() -> void:
	var data := cube()
	check(not data.get_snapshot().has("face_textures"), "untouched textures are not saved")
	var front := face_facing(data, Vector3.BACK)
	var corner := Vector3(0.5, 0.5, 0.5)
	check(face_uvs(data, front)[corner].is_equal_approx(Vector2(0.5, -0.5)), "default texture position")
	EditableMeshOps.set_face_texture(data, [front], Vector2(0.25, 0))
	check(face_uvs(data, front)[corner].is_equal_approx(Vector2(0.25, -0.5)), "offset moves the texture right")
	EditableMeshOps.set_face_texture(data, [front], Vector2.ZERO, 0, Vector2(2, 4))
	check(face_uvs(data, front)[corner].is_equal_approx(Vector2(0.25, -0.125)), "scale makes the texture larger")
	EditableMeshOps.set_face_texture(data, [front], Vector2.ZERO, 90)
	check(face_uvs(data, front)[corner].is_equal_approx(Vector2(-0.5, -0.5)), "rotation turns the texture clockwise")

	for uv_scale in [1.0, 2.5]:
		for angle in [0.0, 90.0, 180.0]:
			EditableMeshOps.set_face_texture(data, [front], Vector2(3, 1), angle)
			EditableMeshOps.fit_face_texture(data, [front], uv_scale)
			var low := Vector2.INF
			var high := -Vector2.INF
			for uv in face_uvs(data, front, uv_scale).values():
				low = low.min(uv)
				high = high.max(uv)
			check(low.is_equal_approx(Vector2.ZERO) or low.length() < 0.0001, "fit starts at 0 (%s, %s): %s" % [uv_scale, angle, low])
			check(high.is_equal_approx(Vector2.ONE), "fit ends at 1 (%s, %s): %s" % [uv_scale, angle, high])

	EditableMeshOps.set_face_texture(data, [front], Vector2(0.1, 0.2), 30, Vector2(2, 3))
	var expected := data.get_face_texture(front)
	var copy := EditableMeshData.new()
	copy.set_snapshot(data.get_snapshot())
	check(copy.get_face_texture(front) == expected, "texture position survives saving")
	var edge := edge_where(data, func(a: Vector3, b: Vector3) -> bool: return a.z > 0.4 and b.z > 0.4 and a.y > 0.4 and b.y > 0.4)
	EditableMeshOps.loop_cut(data, edge[0], edge[1], 1, 0.0)
	var placed := 0
	for face in data.get_face_count():
		if data.get_face_texture(face) == expected:
			placed += 1
			check(data.get_face_normal(face).is_equal_approx(Vector3.BACK), "loop cut keeps the texture on its side")
	check(placed == 2, "both halves of a cut face keep the texture, got %d" % placed)


func test_mirror() -> void:
	for axis in 3:
		var data := cube()
		EditableMeshOps.mirror(data, axis)
		check_closed(data, "mirrored cube, axis %d" % axis)
		check_outward(data, "mirrored cube, axis %d" % axis)
		check_counts(data, 12, 20, 10, "mirrored cube")
		var box := data.build_array_mesh().get_aabb()
		check(box.is_equal_approx(AABB(Vector3.ONE * -0.5, Vector3.ONE)), "a mirrored cube keeps its size")

	for direction in [1.0, -1.0]:
		var half := cube()
		EditableMeshOps.translate_vertices(half, range(8), Vector3(0.5 * direction, 0, 0))
		EditableMeshOps.mirror(half, 0)
		check_closed(half, "half cube at %s" % direction)
		check_outward(half, "half cube at %s" % direction)
		check(is_equal_approx(half.build_array_mesh().get_aabb().size.x, 2.0), "half cube doubles in size")

	var near := cube()
	EditableMeshOps.translate_vertices(near, range(8), Vector3(0.5005, 0, 0))
	var apart := EditableMeshData.new()
	apart.set_snapshot(near.get_snapshot())
	EditableMeshOps.mirror(near, 0, 0.001)
	check_closed(near, "vertices near the middle merge")
	EditableMeshOps.mirror(apart, 0, 0.0001)
	check(apart.get_vertex_count() == 16 and apart.is_closed_manifold(), "vertices farther away stay apart")

	var node := EditableMesh.new()
	node.mesh_data = cube()
	EditableMeshOps.translate_vertices(node.mesh_data, range(8), Vector3(2, 0, 0))
	var before := node.mesh_data.get_snapshot()
	node.mirror_x = true
	check(node.mesh.get_aabb().is_equal_approx(AABB(Vector3(-2.5, -0.5, -0.5), Vector3(5, 1, 1))), "node shows both halves")
	check(node.bake().get_aabb().is_equal_approx(node.mesh.get_aabb()), "bake contains both halves")
	check(node.mesh_data.get_snapshot() == before, "mirror leaves the edited half alone")
	node.mirror_x = false
	check(is_equal_approx(node.mesh.get_aabb().size.x, 1.0), "mirror turns off again")
	node.free()


func volume(data: EditableMeshData) -> float:
	var faces := data.build_array_mesh().get_faces()
	var sum := 0.0
	for index in range(0, faces.size(), 3):
		sum -= faces[index].dot(faces[index + 1].cross(faces[index + 2])) / 6.0
	return sum


func test_level_shapes() -> void:
	var data := EditableMeshData.new()
	var size := Vector3(2, 1, 4)
	EditableMeshOps.create_ramp(data, size)
	check_closed(data, "ramp")
	check_outward(data, "ramp")
	check(data.build_array_mesh().get_aabb().is_equal_approx(AABB(size * -0.5, size)), "ramp size")
	check(is_equal_approx(volume(data), 4.0), "ramp volume, got %s" % volume(data))
	for vertex in data.get_vertices():
		check(vertex.y < 0 or is_equal_approx(vertex.z, -2.0), "ramp rises forward")

	for steps in [1, 5, 64]:
		EditableMeshOps.create_stairs(data, size, steps)
		check_closed(data, "stairs")
		check(data.get_face_count() == steps * 2 + 4, "%d steps: got %d faces" % [steps, data.get_face_count()])
		check(data.build_array_mesh().get_aabb().is_equal_approx(AABB(size * -0.5, size)), "stairs size")
		var expected: float = 8.0 * (steps + 1) / (2.0 * steps)
		check(absf(volume(data) - expected) < 0.001, "%d steps: volume %s, expected %s" % [steps, volume(data), expected])

	EditableMeshOps.create_door_frame(data, Vector3(2, 2.5, 0.5), Vector2(1, 2))
	check_closed(data, "door frame")
	check(is_equal_approx(volume(data), 1.5), "door frame volume, got %s" % volume(data))
	EditableMeshOps.create_arch(data, Vector3(3, 3, 1), Vector2(2, 2.5), 64)
	check_closed(data, "arch")
	check(absf(volume(data) - (9.0 - 3.0 - PI / 2.0)) < 0.01, "arch volume, got %s" % volume(data))
	for opening in [Vector2(9, 9), Vector2(2, 0.5), Vector2(0.1, 1)]:
		EditableMeshOps.create_arch(data, Vector3(3, 3, 1), opening, 8)
		check_closed(data, "arch with opening %s" % opening)
		check(volume(data) > 0.0 and volume(data) < 9.0, "arch with opening %s keeps a volume" % opening)
		EditableMeshOps.create_door_frame(data, Vector3(3, 3, 1), opening)
		check_closed(data, "door frame with opening %s" % opening)


func test_bridge() -> void:
	var data := cube()
	var made := EditableMeshOps.bridge_faces(data, [face_facing(data, Vector3.BACK), face_facing(data, Vector3.FORWARD)])
	check(made.size() == 4 and data.validate() == "", "bridge through a cube makes 4 faces")

	data = cube()
	var top := face_facing(data, Vector3.UP)
	var bottom := face_facing(data, Vector3.DOWN)
	EditableMeshOps.inset_faces(data, [top], 0.2, 0.0, false)
	EditableMeshOps.inset_faces(data, [bottom], 0.2, 0.0, false)
	made = EditableMeshOps.bridge_faces(data, [top, bottom])
	check(made.size() == 4, "tunnel has 4 sides, got %d" % made.size())
	check(data.validate() == "" and data.is_closed_manifold(), "tunnel through a cube is closed")
	check(absf(volume(data) - (1.0 - 0.36)) < 0.001, "tunnel volume, got %s" % volume(data))
	for face in made:
		var center := data.get_face_center(face)
		check(data.get_face_normal(face).dot(Vector3(center.x, 0, center.z)) < 0, "tunnel sides face the inside")

	for counts in [[8, 8], [8, 12], [5, 16]]:
		var tube := EditableMeshData.new()
		EditableMeshOps.create_cylinder(tube, 1.0, 1.0, counts[0], false)
		var other := EditableMeshData.new()
		EditableMeshOps.create_cylinder(other, 1.0, 1.0, counts[1], false)
		EditableMeshOps.translate_vertices(other, range(other.get_vertex_count()), Vector3(0, 3, 0))
		var joined := tube.get_snapshot()
		var added := other.get_snapshot()
		var shift: int = joined["vertices"].size()
		joined["vertices"] += added["vertices"]
		joined["face_sizes"] += added["face_sizes"]
		joined["face_materials"] += added["face_materials"]
		for index in added["face_indices"]:
			joined["face_indices"] = joined["face_indices"] + PackedInt32Array([index + shift])
		tube.set_snapshot(joined)
		var gap := PackedInt32Array()
		var pairs := tube.get_edges()
		for index in range(0, pairs.size(), 2):
			var from := tube.get_vertex(pairs[index]).y
			var to := tube.get_vertex(pairs[index + 1]).y
			if from == to and (is_equal_approx(from, 0.5) or is_equal_approx(from, 2.5)):
				gap.append_array([pairs[index], pairs[index + 1]])
		made = EditableMeshOps.bridge_edges(tube, gap)
		check(made.size() == maxi(counts[0], counts[1]) + (0 if counts[0] == counts[1] else mini(counts[0], counts[1]) - gcd(counts[0], counts[1])), "bridge %s: %d faces" % [counts, made.size()])
		check(tube.validate() == "", "bridge %s is valid" % [counts])
		check(EditableMeshOps.get_boundary_edges(tube).size() / 2 == counts[0] + counts[1], "bridge %s only leaves the outer ends open" % [counts])
		for face in made:
			var center := tube.get_face_center(face)
			check(tube.get_face_normal(face).dot(Vector3(center.x, 0, center.z)) > 0, "bridge %s faces outward" % [counts])

	data = cube()
	var before := data.get_snapshot()
	check(EditableMeshOps.bridge_faces(data, [top]).is_empty() and data.get_snapshot() == before, "one face cannot be bridged")
	check(EditableMeshOps.bridge_edges(data, data.get_edges()).is_empty() and data.get_snapshot() == before, "closed edges cannot be bridged")
	check(EditableMeshOps.bridge_faces(data, [0, 2]).is_empty() and data.get_snapshot() == before, "touching faces cannot be bridged")


func gcd(first: int, second: int) -> int:
	return first if second == 0 else gcd(second, first % second)


func test_from_mesh() -> void:
	var data := EditableMeshData.new()
	var box := BoxMesh.new()
	box.size = Vector3(1, 2, 3)
	check(EditableMeshOps.create_from_mesh(data, box), "box converts")
	check_counts(data, 8, 12, 6, "converted box")
	check_closed(data, "converted box")
	check_outward(data, "converted box")
	check(is_equal_approx(volume(data), 6.0), "converted box volume")

	var cylinder := CylinderMesh.new()
	cylinder.radial_segments = 16
	cylinder.rings = 0
	EditableMeshOps.create_from_mesh(data, cylinder)
	check_closed(data, "converted cylinder")
	check(data.get_face_count() == 18, "converted cylinder has 18 faces, got %d" % data.get_face_count())
	var sphere := SphereMesh.new()
	EditableMeshOps.create_from_mesh(data, sphere)
	check_closed(data, "converted sphere")
	check_outward(data, "converted sphere")

	var source := cube()
	EditableMeshOps.loop_cut(source, 0, 1, 1, 0.0)
	EditableMeshOps.set_face_material(source, [0, 1], 1)
	var two := source.build_array_mesh()
	EditableMeshOps.create_from_mesh(data, two)
	check(data.build_array_mesh().get_surface_count() == 2, "materials keep their slots")
	check(is_equal_approx(volume(data), 1.0), "converted cut cube keeps its volume")
	check(not EditableMeshOps.create_from_mesh(data, ArrayMesh.new()), "an empty mesh is refused")


func test_bevel_vertices() -> void:
	var data := cube()
	EditableMeshOps.bevel_vertices(data, [0], 0.2)
	check_counts(data, 10, 15, 7, "one beveled corner")
	check_closed(data, "one beveled corner")
	check_outward(data, "one beveled corner")
	check(absf(volume(data) - (1.0 - 0.008 / 6.0)) < 0.0001, "one corner volume, got %s" % volume(data))
	for segments in [1, 2, 5]:
		for width in [0.1, 0.3, 9.0]:
			data = cube()
			var made := EditableMeshOps.bevel_vertices(data, range(8), width, segments)
			var label := "all corners, width %s, %d segments" % [width, segments]
			check_closed(data, label)
			check_outward(data, label)
			check(volume(data) < 1.0 and volume(data) > 0.5, label + ": volume %s" % volume(data))
			check(made.size() == data.get_vertex_count(), label + ": returns the new vertices")
	data = EditableMeshData.new()
	EditableMeshOps.create_plane(data, Vector2(2, 2), 0)
	EditableMeshOps.bevel_vertices(data, range(4), 0.5, 4)
	check(data.get_face_count() == 1 and data.get_vertex_count() == 20 and data.validate() == "", "plane corners get round")
	check(data.get_face_normal(0).is_equal_approx(Vector3.UP), "round plane still faces up")
	EditableMeshOps.create_plane(data, Vector2(2, 2), 1)
	EditableMeshOps.bevel_vertices(data, [1, 4], 0.2, 1)
	check(data.validate() == "", "edge and middle of a plane bevel")
	for face in data.get_face_count():
		check(data.get_face_normal(face).is_equal_approx(Vector3.UP), "plane bevel keeps facing up")


func test_bevel_is_round() -> void:
	var data := cube()
	EditableMeshOps.bevel_edges(data, data.get_edges(), 0.2, 6)
	check_closed(data, "round corners")
	check_outward(data, "round corners")
	for vertex in data.get_vertices():
		var nearest := vertex.clamp(Vector3.ONE * -0.3, Vector3.ONE * 0.3)
		check(absf(vertex.distance_to(nearest) - 0.2) < 0.001, "round corners: %s is on the surface" % vertex)


func test_merge_onto_others() -> void:
	var data := cube()
	var top := face_facing(data, Vector3.UP)
	var loop := data.get_face_vertices(top)
	var target := data.get_vertex(loop[1])
	data.set_vertex(loop[0], target + Vector3(0.0005, 0, 0))
	check(EditableMeshOps.merge_onto_others(data, [loop[0]]) == 1, "a corner merges onto its neighbour")
	check(data.validate() == "" and data.is_closed_manifold(), "merged corner is closed")
	check(data.get_vertices().has(target), "the vertex that stayed keeps its place")
	data = cube()
	data.set_vertex(loop[0], target + Vector3(0.01, 0, 0))
	check(EditableMeshOps.merge_onto_others(data, [loop[0]]) == 0 and data.get_vertex_count() == 8, "far vertices stay apart")
	data.set_vertex(loop[0], target)
	check(EditableMeshOps.merge_onto_others(data, [loop[0], loop[1]]) == 0, "moved vertices do not merge with each other")
	check(EditableMeshOps.merge_onto_others(data, []) == 0 and data.get_vertex_count() == 8, "nothing moved, nothing merged")


func test_change() -> void:
	var data := EditableMeshData.new()
	EditableMeshOps.create_plane(data, Vector2(10, 10), 99)
	var steps: Array[Callable] = [
		func() -> void: data.set_vertex(5000, Vector3(1, 2, 3)),
		func() -> void: EditableMeshOps.extrude_faces(data, [5000, 5001], 0.5),
		func() -> void: EditableMeshOps.set_face_texture(data, [3], Vector2(1, 0)),
		func() -> void: EditableMeshOps.set_face_material(data, [3], 2),
		func() -> void: EditableMeshOps.delete_faces(data, [10, 400, 9000]),
		func() -> void: EditableMeshOps.set_face_texture(data, range(data.get_face_count()), Vector2.ZERO),
		func() -> void: EditableMeshOps.create_cube(data, Vector3.ONE, 0),
		func() -> void: pass,
	]
	var states := [data.get_snapshot()]
	var changes := []
	for step in steps:
		step.call()
		changes.append(data.get_change_from(states.back()))
		states.append(data.get_snapshot())
	check(var_to_bytes(changes[0]).size() * 100 < var_to_bytes(states[0]).size(), "moving one vertex stores little: %d of %d bytes" % [var_to_bytes(changes[0]).size(), var_to_bytes(states[0]).size()])
	check(changes.back().is_empty(), "no change stores nothing")
	for round in 2:
		for index in range(changes.size() - 1, -1, -1):
			data.apply_change(changes[index], false)
			check(data.get_snapshot() == states[index], "undo of step %d" % index)
		for index in changes.size():
			data.apply_change(changes[index], true)
			check(data.get_snapshot() == states[index + 1], "redo of step %d" % index)


func knife_check(data: EditableMeshData, points: PackedVector3Array, faces: int, label: String, direction := Vector3.FORWARD) -> PackedInt32Array:
	var before := volume(data)
	var cuts := EditableMeshOps.knife(data, points, direction)
	check(data.validate() == "", "%s: %s" % [label, data.validate()])
	check(data.get_face_count() == faces, "%s: expected %d faces, got %d" % [label, faces, data.get_face_count()])
	check(absf(volume(data) - before) < 0.0001, "%s: volume changed from %s to %s" % [label, before, volume(data)])
	return cuts


func test_knife() -> void:
	var data := cube()
	var cuts := knife_check(data, [Vector3(-0.5, 0.1, 0.5), Vector3(0.5, -0.2, 0.5)], 7, "edge to edge")
	check(cuts.size() == 2, "edge to edge makes one edge")
	check_closed(data, "edge to edge")

	data = cube()
	knife_check(data, [Vector3(-0.5, 0.5, 0.5), Vector3(0.5, -0.5, 0.5)], 7, "corner to corner")
	check(data.get_vertex_count() == 8, "corner to corner adds no vertices")
	check_closed(data, "corner to corner")

	data = cube()
	knife_check(data, [Vector3(-0.5, 0, 0.5), Vector3(0, 0.2, 0.5), Vector3(0.1, -0.2, 0.5), Vector3(0.5, 0, 0.5)], 7, "bent line")
	check(data.get_vertex_count() == 12, "bent line adds 4 vertices, got %d" % data.get_vertex_count())
	check_closed(data, "bent line")

	EditableMeshOps.create_cube(data, Vector3.ONE, 3)
	cuts = knife_check(data, [Vector3(-0.5, 0.03, 0.5), Vector3(0.5, 0.11, 0.5)], 100, "across 4 faces")
	check(cuts.size() == 8, "across 4 faces makes 4 edges, got %d" % (cuts.size() / 2))
	check_closed(data, "across 4 faces")
	knife_check(data, [Vector3(0.02, 0.5, 0.5), Vector3(-0.03, -0.5, 0.5)], 106, "across an earlier cut")
	check_closed(data, "across an earlier cut")

	data = cube()
	var view := Vector3(-1, -1, -1).normalized()
	knife_check(data, [Vector3(-0.5, 0.1, 0.5), Vector3(0.5, 0.2, -0.5)], 9, "over three sides", view)
	check_closed(data, "over three sides")

	data = cube()
	knife_check(data, [Vector3(-0.5, -0.4, 0.5), Vector3(0.5, -0.4, -0.5)], 8, "around a corner edge", view)
	check_closed(data, "around a corner edge")

	data = cube()
	knife_check(data, [Vector3(-0.5, 0.5, 0.5), Vector3(0.5, 0.5, 0.5)], 6, "along an edge")
	knife_check(data, [Vector3(-0.2, 0.2, 0.5), Vector3(0.2, -0.2, 0.5)], 6, "inside one face")
	check_counts(data, 8, 12, 6, "cuts that end inside a face leave nothing behind")
	knife_check(data, [Vector3(-0.5, 0, 0.5), Vector3(0.2, -0.2, 0.5)], 6, "ending inside a face")
	check_counts(data, 8, 12, 6, "a loose end leaves nothing behind")
	knife_check(data, [Vector3(0, 0, 0.5), Vector3(-0.5, 0.1, 0.5), Vector3(-0.1, 0.2, 0.5), Vector3(0.1, 0.5, 0.5)], 7, "starting inside a face")
	check_closed(data, "starting inside a face")
	var before := data.get_snapshot()
	check(EditableMeshOps.knife(data, [Vector3(-0.5, 0.1, 0.5), Vector3(-0.5, 0.1, -0.5)], Vector3.FORWARD).is_empty() and data.get_snapshot() == before, "cutting to a hidden point changes nothing")

	EditableMeshOps.create_arch(data, Vector3(3, 3, 0.5), Vector2(2, 2.5), 12)
	var faces := data.get_face_count()
	knife_check(data, [Vector3(-1.5, 1.4, 0.25), Vector3(1.5, 1.2, 0.25)], faces + 14, "across an arch")
	check(data.is_closed_manifold(), "cut arch is closed")

	var random := RandomNumberGenerator.new()
	random.seed = 7
	for round in 60:
		EditableMeshOps.create_cube(data, Vector3.ONE, 2)
		var points := PackedVector3Array([Vector3(-0.5, random.randf_range(-0.5, 0.5), 0.5)])
		for step in random.randi_range(0, 5):
			points.append(Vector3(random.randf_range(-0.5, 0.5), random.randf_range(-0.5, 0.5), 0.5))
		points.append(Vector3(0.5, random.randf_range(-0.5, 0.5), 0.5))
		cuts = EditableMeshOps.knife(data, points, Vector3.FORWARD)
		check(not cuts.is_empty(), "random cut %d works" % round)
		check(data.validate() == "" and data.is_closed_manifold(), "random cut %d is closed" % round)
		check(absf(volume(data) - 1.0) < 0.0005, "random cut %d keeps the volume, got %s" % [round, volume(data)])
