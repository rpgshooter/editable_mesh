#include "editable_mesh_ops.h"

#include "mesh_ops.h"
#include "knife.h"
#include "mesh_import.h"
#include "packed_arrays.h"
#include "primitives.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <algorithm>

void EditableMeshOps::_bind_methods() {
	ClassDB::bind_static_method("EditableMeshOps", D_METHOD("translate_vertices", "data", "vertices", "offset"), &EditableMeshOps::translate_vertices);
	ClassDB::bind_static_method("EditableMeshOps", D_METHOD("transform_vertices", "data", "vertices", "transform"), &EditableMeshOps::transform_vertices);
	ClassDB::bind_static_method("EditableMeshOps", D_METHOD("create_cube", "data", "size", "subdivisions"), &EditableMeshOps::create_cube, DEFVAL(Vector3(1, 1, 1)), DEFVAL(0));
	ClassDB::bind_static_method("EditableMeshOps", D_METHOD("create_plane", "data", "size", "subdivisions"), &EditableMeshOps::create_plane, DEFVAL(Vector2(2, 2)), DEFVAL(0));
	ClassDB::bind_static_method("EditableMeshOps", D_METHOD("create_cylinder", "data", "radius", "height", "segments", "caps"), &EditableMeshOps::create_cylinder, DEFVAL(0.5), DEFVAL(1.0), DEFVAL(16), DEFVAL(true));
	ClassDB::bind_static_method("EditableMeshOps", D_METHOD("create_uv_sphere", "data", "radius", "rings", "segments"), &EditableMeshOps::create_uv_sphere, DEFVAL(0.5), DEFVAL(8), DEFVAL(16));
	ClassDB::bind_static_method("EditableMeshOps", D_METHOD("create_ramp", "data", "size"), &EditableMeshOps::create_ramp);
	ClassDB::bind_static_method("EditableMeshOps", D_METHOD("create_stairs", "data", "size", "steps"), &EditableMeshOps::create_stairs);
	ClassDB::bind_static_method("EditableMeshOps", D_METHOD("create_arch", "data", "size", "opening", "segments"), &EditableMeshOps::create_arch);
	ClassDB::bind_static_method("EditableMeshOps", D_METHOD("create_door_frame", "data", "size", "opening"), &EditableMeshOps::create_door_frame);
	ClassDB::bind_static_method("EditableMeshOps", D_METHOD("create_from_mesh", "data", "mesh"), &EditableMeshOps::create_from_mesh);
	ClassDB::bind_static_method("EditableMeshOps", D_METHOD("bridge_edges", "data", "edge_pairs"), &EditableMeshOps::bridge_edges);
	ClassDB::bind_static_method("EditableMeshOps", D_METHOD("bridge_faces", "data", "faces"), &EditableMeshOps::bridge_faces);
	ClassDB::bind_static_method("EditableMeshOps", D_METHOD("extrude_faces", "data", "faces", "distance"), &EditableMeshOps::extrude_faces);
	ClassDB::bind_static_method("EditableMeshOps", D_METHOD("extrude_edges", "data", "edge_pairs", "offset"), &EditableMeshOps::extrude_edges);
	ClassDB::bind_static_method("EditableMeshOps", D_METHOD("inset_faces", "data", "faces", "thickness", "depth", "individual"), &EditableMeshOps::inset_faces, DEFVAL(0.0), DEFVAL(false));
	ClassDB::bind_static_method("EditableMeshOps", D_METHOD("bevel_edges", "data", "edge_pairs", "width", "segments"), &EditableMeshOps::bevel_edges, DEFVAL(1));
	ClassDB::bind_static_method("EditableMeshOps", D_METHOD("bevel_vertices", "data", "vertices", "width", "segments"), &EditableMeshOps::bevel_vertices, DEFVAL(1));
	ClassDB::bind_static_method("EditableMeshOps", D_METHOD("knife", "data", "points", "view_direction"), &EditableMeshOps::knife);
	ClassDB::bind_static_method("EditableMeshOps", D_METHOD("merge_onto_others", "data", "vertices", "distance"), &EditableMeshOps::merge_onto_others, DEFVAL(0.001));
	ClassDB::bind_static_method("EditableMeshOps", D_METHOD("loop_cut", "data", "edge_a", "edge_b", "cuts", "slide"), &EditableMeshOps::loop_cut, DEFVAL(1), DEFVAL(0.0));
	ClassDB::bind_static_method("EditableMeshOps", D_METHOD("delete_faces", "data", "faces"), &EditableMeshOps::delete_faces);
	ClassDB::bind_static_method("EditableMeshOps", D_METHOD("delete_vertices", "data", "vertices"), &EditableMeshOps::delete_vertices);
	ClassDB::bind_static_method("EditableMeshOps", D_METHOD("delete_edges", "data", "edge_pairs"), &EditableMeshOps::delete_edges);
	ClassDB::bind_static_method("EditableMeshOps", D_METHOD("delete_only_faces", "data", "faces"), &EditableMeshOps::delete_only_faces);
	ClassDB::bind_static_method("EditableMeshOps", D_METHOD("flip_faces", "data", "faces"), &EditableMeshOps::flip_faces);
	ClassDB::bind_static_method("EditableMeshOps", D_METHOD("set_face_material", "data", "faces", "material"), &EditableMeshOps::set_face_material);
	ClassDB::bind_static_method("EditableMeshOps", D_METHOD("set_face_texture", "data", "faces", "offset", "rotation_degrees", "scale"), &EditableMeshOps::set_face_texture, DEFVAL(0.0), DEFVAL(Vector2(1, 1)));
	ClassDB::bind_static_method("EditableMeshOps", D_METHOD("fit_face_texture", "data", "faces", "uv_scale"), &EditableMeshOps::fit_face_texture, DEFVAL(1.0));
	ClassDB::bind_static_method("EditableMeshOps", D_METHOD("mirror", "data", "axis", "merge_distance", "bisect"), &EditableMeshOps::mirror, DEFVAL(0.001), DEFVAL(true));
	ClassDB::bind_static_method("EditableMeshOps", D_METHOD("dissolve_faces", "data", "faces"), &EditableMeshOps::dissolve_faces);
	ClassDB::bind_static_method("EditableMeshOps", D_METHOD("dissolve_edges", "data", "edge_pairs"), &EditableMeshOps::dissolve_edges);
	ClassDB::bind_static_method("EditableMeshOps", D_METHOD("dissolve_vertices", "data", "vertices"), &EditableMeshOps::dissolve_vertices);
	ClassDB::bind_static_method("EditableMeshOps", D_METHOD("limited_dissolve", "data", "max_angle_degrees", "faces"), &EditableMeshOps::limited_dissolve, DEFVAL(5.0), DEFVAL(PackedInt32Array()));
	ClassDB::bind_static_method("EditableMeshOps", D_METHOD("fill_vertices", "data", "vertices", "facing"), &EditableMeshOps::fill_vertices, DEFVAL(Vector3()));
	// mode: 0 = at center, 1 = at first, 2 = at last, 3 = collapse
	ClassDB::bind_static_method("EditableMeshOps", D_METHOD("merge_vertices", "data", "vertices", "mode"), &EditableMeshOps::merge_vertices, DEFVAL(0));
	ClassDB::bind_static_method("EditableMeshOps", D_METHOD("merge_by_distance", "data", "vertices", "distance"), &EditableMeshOps::merge_by_distance, DEFVAL(PackedInt32Array()), DEFVAL(0.001));
	ClassDB::bind_static_method("EditableMeshOps", D_METHOD("split_faces", "data", "faces"), &EditableMeshOps::split_faces);
	ClassDB::bind_static_method("EditableMeshOps", D_METHOD("duplicate_faces", "data", "faces"), &EditableMeshOps::duplicate_faces);
	ClassDB::bind_static_method("EditableMeshOps", D_METHOD("get_boundary_edges", "data", "faces"), &EditableMeshOps::get_boundary_edges, DEFVAL(PackedInt32Array()));
	ClassDB::bind_static_method("EditableMeshOps", D_METHOD("get_non_manifold_edges", "data"), &EditableMeshOps::get_non_manifold_edges);
}

void EditableMeshOps::translate_vertices(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_verts, const Vector3 &p_offset) {
	ERR_FAIL_COND(p_data.is_null());
	transform_vertices(p_data, p_verts, Transform3D(Basis(), p_offset));
}

void EditableMeshOps::transform_vertices(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_verts, const Transform3D &p_transform) {
	ERR_FAIL_COND(p_data.is_null());
	em::ops::transform_vertices(p_data->edit_poly(), em::to_indices(p_verts), p_transform);
	p_data->notify_changed();
}

void EditableMeshOps::create_cube(const Ref<EditableMeshData> &p_data, const Vector3 &p_size, int p_subdivisions) {
	ERR_FAIL_COND(p_data.is_null());
	p_data->set_poly(em::primitives::cube(p_size, p_subdivisions));
}

void EditableMeshOps::create_plane(const Ref<EditableMeshData> &p_data, const Vector2 &p_size, int p_subdivisions) {
	ERR_FAIL_COND(p_data.is_null());
	p_data->set_poly(em::primitives::plane(Vector3(p_size.x, 0, p_size.y), p_subdivisions));
}

void EditableMeshOps::create_cylinder(const Ref<EditableMeshData> &p_data, real_t p_radius, real_t p_height, int p_segments, bool p_caps) {
	ERR_FAIL_COND(p_data.is_null());
	p_data->set_poly(em::primitives::cylinder(p_radius, p_height, p_segments, p_caps));
}

void EditableMeshOps::create_uv_sphere(const Ref<EditableMeshData> &p_data, real_t p_radius, int p_rings, int p_segments) {
	ERR_FAIL_COND(p_data.is_null());
	p_data->set_poly(em::primitives::uv_sphere(p_radius, p_rings, p_segments));
}

void EditableMeshOps::create_ramp(const Ref<EditableMeshData> &p_data, const Vector3 &p_size) {
	ERR_FAIL_COND(p_data.is_null());
	p_data->set_poly(em::primitives::ramp(p_size));
}

void EditableMeshOps::create_stairs(const Ref<EditableMeshData> &p_data, const Vector3 &p_size, int p_steps) {
	ERR_FAIL_COND(p_data.is_null());
	p_data->set_poly(em::primitives::stairs(p_size, p_steps));
}

void EditableMeshOps::create_arch(const Ref<EditableMeshData> &p_data, const Vector3 &p_size, const Vector2 &p_opening, int p_segments) {
	ERR_FAIL_COND(p_data.is_null());
	p_data->set_poly(em::primitives::arch(p_size, p_opening.x, p_opening.y, p_segments));
}

void EditableMeshOps::create_door_frame(const Ref<EditableMeshData> &p_data, const Vector3 &p_size, const Vector2 &p_opening) {
	ERR_FAIL_COND(p_data.is_null());
	p_data->set_poly(em::primitives::door_frame(p_size, p_opening.x, p_opening.y));
}

bool EditableMeshOps::create_from_mesh(const Ref<EditableMeshData> &p_data, const Ref<Mesh> &p_mesh) {
	ERR_FAIL_COND_V(p_data.is_null() || p_mesh.is_null(), false);
	const em::PolyMesh poly = em::from_mesh(p_mesh);
	if (poly.faces.empty()) {
		return false;
	}
	p_data->set_poly(poly);
	return true;
}

PackedInt32Array EditableMeshOps::bridge_edges(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_edge_pairs) {
	ERR_FAIL_COND_V(p_data.is_null(), PackedInt32Array());
	const std::vector<int> result = em::ops::bridge_edges(p_data->edit_poly(), em::to_edges(p_edge_pairs));
	p_data->notify_changed();
	return em::from_indices(result);
}

PackedInt32Array EditableMeshOps::bridge_faces(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_faces) {
	ERR_FAIL_COND_V(p_data.is_null(), PackedInt32Array());
	const std::vector<int> result = em::ops::bridge_faces(p_data->edit_poly(), em::to_indices(p_faces));
	p_data->notify_changed();
	return em::from_indices(result);
}

PackedInt32Array EditableMeshOps::extrude_faces(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_faces, real_t p_distance) {
	ERR_FAIL_COND_V(p_data.is_null(), PackedInt32Array());
	const std::vector<int> result = em::ops::extrude_faces(p_data->edit_poly(), em::to_indices(p_faces), p_distance);
	p_data->notify_changed();
	return em::from_indices(result);
}

PackedInt32Array EditableMeshOps::extrude_edges(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_edge_pairs, const Vector3 &p_offset) {
	ERR_FAIL_COND_V(p_data.is_null(), PackedInt32Array());
	const std::vector<em::ops::EdgeRef> result = em::ops::extrude_edges(p_data->edit_poly(), em::to_edges(p_edge_pairs), p_offset);
	p_data->notify_changed();
	return em::from_edges(result);
}

PackedInt32Array EditableMeshOps::inset_faces(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_faces, real_t p_thickness, real_t p_depth, bool p_individual) {
	ERR_FAIL_COND_V(p_data.is_null(), PackedInt32Array());
	const std::vector<int> result = em::ops::inset_faces(p_data->edit_poly(), em::to_indices(p_faces), p_thickness, p_depth, p_individual);
	p_data->notify_changed();
	return em::from_indices(result);
}

PackedInt32Array EditableMeshOps::bevel_edges(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_edge_pairs, real_t p_width, int p_segments) {
	ERR_FAIL_COND_V(p_data.is_null(), PackedInt32Array());
	int skipped = 0;
	const std::vector<int> result = em::ops::bevel_edges(p_data->edit_poly(), em::to_edges(p_edge_pairs), p_width, p_segments, &skipped);
	if (skipped > 0) {
		UtilityFunctions::push_warning("EditableMesh: skipped ", skipped, " edge(s) that touch open or non-manifold geometry.");
	}
	p_data->notify_changed();
	return em::from_indices(result);
}

PackedInt32Array EditableMeshOps::bevel_vertices(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_verts, real_t p_width, int p_segments) {
	ERR_FAIL_COND_V(p_data.is_null(), PackedInt32Array());
	const std::vector<int> result = em::ops::bevel_vertices(p_data->edit_poly(), em::to_indices(p_verts), p_width, p_segments);
	p_data->notify_changed();
	return em::from_indices(result);
}

PackedInt32Array EditableMeshOps::knife(const Ref<EditableMeshData> &p_data, const PackedVector3Array &p_points, const Vector3 &p_view_direction) {
	ERR_FAIL_COND_V(p_data.is_null(), PackedInt32Array());
	em::PolyMesh poly = p_data->get_poly();
	em::ops::Knife knife;
	const em::ops::KnifeView view = { Vector3(), p_view_direction, true };
	for (int64_t i = 0; i < p_points.size(); i++) {
		const em::ops::KnifePoint point = em::ops::locate_on_surface(poly, p_points[i], p_view_direction);
		if ((point.vert < 0 && point.edge.a < 0 && point.face < 0) || !knife.add_point(poly, point, view)) {
			return PackedInt32Array();
		}
	}
	const std::vector<em::ops::EdgeRef> result = knife.finish(poly);
	p_data->set_poly(poly);
	return em::from_edges(result);
}

int EditableMeshOps::merge_onto_others(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_verts, real_t p_distance) {
	ERR_FAIL_COND_V(p_data.is_null(), 0);
	std::vector<int> verts = em::to_indices(p_verts);
	for (int vert : verts) {
		ERR_FAIL_INDEX_V(vert, p_data->get_vertex_count(), 0);
	}
	const int removed = em::ops::merge_onto_others(p_data->edit_poly(), verts, p_distance);
	p_data->notify_changed();
	return removed;
}

PackedInt32Array EditableMeshOps::loop_cut(const Ref<EditableMeshData> &p_data, int p_edge_a, int p_edge_b, int p_cuts, real_t p_slide) {
	ERR_FAIL_COND_V(p_data.is_null(), PackedInt32Array());
	const std::vector<em::ops::EdgeRef> result = em::ops::loop_cut(p_data->edit_poly(), { p_edge_a, p_edge_b }, p_cuts, p_slide);
	p_data->notify_changed();
	return em::from_edges(result);
}

void EditableMeshOps::delete_faces(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_faces) {
	ERR_FAIL_COND(p_data.is_null());
	em::ops::delete_faces(p_data->edit_poly(), em::to_indices(p_faces));
	p_data->notify_changed();
}

void EditableMeshOps::delete_vertices(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_verts) {
	ERR_FAIL_COND(p_data.is_null());
	em::ops::delete_vertices(p_data->edit_poly(), em::to_indices(p_verts));
	p_data->notify_changed();
}

void EditableMeshOps::delete_edges(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_edge_pairs) {
	ERR_FAIL_COND(p_data.is_null());
	em::ops::delete_edges(p_data->edit_poly(), em::to_edges(p_edge_pairs));
	p_data->notify_changed();
}

void EditableMeshOps::delete_only_faces(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_faces) {
	ERR_FAIL_COND(p_data.is_null());
	em::ops::delete_only_faces(p_data->edit_poly(), em::to_indices(p_faces));
	p_data->notify_changed();
}

void EditableMeshOps::flip_faces(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_faces) {
	ERR_FAIL_COND(p_data.is_null());
	em::ops::flip_faces(p_data->edit_poly(), em::to_indices(p_faces));
	p_data->notify_changed();
}

void EditableMeshOps::set_face_material(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_faces, int p_material) {
	ERR_FAIL_COND(p_data.is_null());
	em::ops::set_face_material(p_data->edit_poly(), em::to_indices(p_faces), p_material);
	p_data->notify_changed();
}

void EditableMeshOps::set_face_texture(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_faces, const Vector2 &p_offset, real_t p_rotation, const Vector2 &p_scale) {
	ERR_FAIL_COND(p_data.is_null());
	em::ops::set_face_texture(p_data->edit_poly(), em::to_indices(p_faces), { p_offset, p_rotation, p_scale });
	p_data->notify_changed();
}

void EditableMeshOps::fit_face_texture(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_faces, real_t p_uv_scale) {
	ERR_FAIL_COND(p_data.is_null());
	em::ops::fit_face_texture(p_data->edit_poly(), em::to_indices(p_faces), p_uv_scale);
	p_data->notify_changed();
}

void EditableMeshOps::mirror(const Ref<EditableMeshData> &p_data, int p_axis, real_t p_merge_distance, bool p_bisect) {
	ERR_FAIL_COND(p_data.is_null());
	ERR_FAIL_INDEX(p_axis, 3);
	p_data->edit_poly().mirror(p_axis, p_merge_distance, p_bisect);
	p_data->notify_changed();
}

PackedInt32Array EditableMeshOps::dissolve_faces(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_faces) {
	ERR_FAIL_COND_V(p_data.is_null(), PackedInt32Array());
	const std::vector<int> result = em::ops::dissolve_faces(p_data->edit_poly(), em::to_indices(p_faces));
	p_data->notify_changed();
	return em::from_indices(result);
}

PackedInt32Array EditableMeshOps::dissolve_edges(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_edge_pairs) {
	ERR_FAIL_COND_V(p_data.is_null(), PackedInt32Array());
	const std::vector<int> result = em::ops::dissolve_edges(p_data->edit_poly(), em::to_edges(p_edge_pairs));
	p_data->notify_changed();
	return em::from_indices(result);
}

PackedInt32Array EditableMeshOps::dissolve_vertices(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_verts) {
	ERR_FAIL_COND_V(p_data.is_null(), PackedInt32Array());
	const std::vector<int> result = em::ops::dissolve_vertices(p_data->edit_poly(), em::to_indices(p_verts));
	p_data->notify_changed();
	return em::from_indices(result);
}

PackedInt32Array EditableMeshOps::limited_dissolve(const Ref<EditableMeshData> &p_data, real_t p_max_angle_degrees, const PackedInt32Array &p_faces) {
	ERR_FAIL_COND_V(p_data.is_null(), PackedInt32Array());
	const std::vector<int> result = em::ops::limited_dissolve(p_data->edit_poly(), em::to_indices(p_faces), p_max_angle_degrees);
	p_data->notify_changed();
	return em::from_indices(result);
}

int EditableMeshOps::fill_vertices(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_verts, const Vector3 &p_facing) {
	ERR_FAIL_COND_V(p_data.is_null(), -1);
	const int face = em::ops::fill_vertices(p_data->edit_poly(), em::to_indices(p_verts), p_facing);
	if (face >= 0) {
		p_data->notify_changed();
	}
	return face;
}

int EditableMeshOps::merge_vertices(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_verts, int p_mode) {
	ERR_FAIL_COND_V(p_data.is_null(), 0);
	const int removed = em::ops::merge_vertices(p_data->edit_poly(), em::to_indices(p_verts), em::ops::MergeMode(std::clamp(p_mode, 0, 3)));
	p_data->notify_changed();
	return removed;
}

int EditableMeshOps::merge_by_distance(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_verts, real_t p_distance) {
	ERR_FAIL_COND_V(p_data.is_null(), 0);
	const int removed = em::ops::merge_by_distance(p_data->edit_poly(), em::to_indices(p_verts), p_distance);
	p_data->notify_changed();
	return removed;
}

void EditableMeshOps::split_faces(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_faces) {
	ERR_FAIL_COND(p_data.is_null());
	em::ops::split_faces(p_data->edit_poly(), em::to_indices(p_faces));
	p_data->notify_changed();
}

PackedInt32Array EditableMeshOps::duplicate_faces(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_faces) {
	ERR_FAIL_COND_V(p_data.is_null(), PackedInt32Array());
	const std::vector<int> result = em::ops::duplicate_faces(p_data->edit_poly(), em::to_indices(p_faces), {});
	p_data->notify_changed();
	return em::from_indices(result);
}

PackedInt32Array EditableMeshOps::get_boundary_edges(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_faces) {
	ERR_FAIL_COND_V(p_data.is_null(), PackedInt32Array());
	return em::from_edges(em::ops::boundary_edges(p_data->get_poly(), em::to_indices(p_faces)));
}

PackedInt32Array EditableMeshOps::get_non_manifold_edges(const Ref<EditableMeshData> &p_data) {
	ERR_FAIL_COND_V(p_data.is_null(), PackedInt32Array());
	return em::from_edges(em::ops::non_manifold_edges(p_data->get_poly()));
}
