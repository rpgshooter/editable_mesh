#pragma once

#include "../editable_mesh_data.h"

#include <godot_cpp/classes/object.hpp>

using namespace godot;

class EditableMeshOps : public Object {
	GDCLASS(EditableMeshOps, Object);

protected:
	static void _bind_methods();

public:
	static void translate_vertices(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_verts, const Vector3 &p_offset);
	static void transform_vertices(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_verts, const Transform3D &p_transform);
	static void create_cube(const Ref<EditableMeshData> &p_data, const Vector3 &p_size, int p_subdivisions);
	static void create_plane(const Ref<EditableMeshData> &p_data, const Vector2 &p_size, int p_subdivisions);
	static void create_cylinder(const Ref<EditableMeshData> &p_data, real_t p_radius, real_t p_height, int p_segments, bool p_caps);
	static void create_uv_sphere(const Ref<EditableMeshData> &p_data, real_t p_radius, int p_rings, int p_segments);
	static void create_ramp(const Ref<EditableMeshData> &p_data, const Vector3 &p_size);
	static void create_stairs(const Ref<EditableMeshData> &p_data, const Vector3 &p_size, int p_steps);
	static void create_arch(const Ref<EditableMeshData> &p_data, const Vector3 &p_size, const Vector2 &p_opening, int p_segments);
	static void create_door_frame(const Ref<EditableMeshData> &p_data, const Vector3 &p_size, const Vector2 &p_opening);
	static bool create_from_mesh(const Ref<EditableMeshData> &p_data, const Ref<Mesh> &p_mesh);
	static PackedInt32Array bridge_edges(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_edge_pairs);
	static PackedInt32Array bridge_faces(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_faces);
	static PackedInt32Array extrude_faces(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_faces, real_t p_distance);
	static PackedInt32Array extrude_edges(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_edge_pairs, const Vector3 &p_offset);
	static PackedInt32Array inset_faces(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_faces, real_t p_thickness, real_t p_depth, bool p_individual);
	static PackedInt32Array bevel_edges(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_edge_pairs, real_t p_width, int p_segments);
	static PackedInt32Array bevel_vertices(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_verts, real_t p_width, int p_segments);
	static PackedInt32Array knife(const Ref<EditableMeshData> &p_data, const PackedVector3Array &p_points, const Vector3 &p_view_direction);
	static int merge_onto_others(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_verts, real_t p_distance);
	static PackedInt32Array loop_cut(const Ref<EditableMeshData> &p_data, int p_edge_a, int p_edge_b, int p_cuts, real_t p_slide);
	static void delete_faces(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_faces);
	static void delete_vertices(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_verts);
	static void delete_edges(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_edge_pairs);
	static void delete_only_faces(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_faces);
	static void flip_faces(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_faces);
	static void set_face_material(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_faces, int p_material);
	static void set_face_texture(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_faces, const Vector2 &p_offset, real_t p_rotation, const Vector2 &p_scale);
	static void fit_face_texture(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_faces, real_t p_uv_scale);
	static void mirror(const Ref<EditableMeshData> &p_data, int p_axis, real_t p_merge_distance, bool p_bisect);
	static PackedInt32Array dissolve_faces(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_faces);
	static PackedInt32Array dissolve_edges(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_edge_pairs);
	static PackedInt32Array dissolve_vertices(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_verts);
	static PackedInt32Array limited_dissolve(const Ref<EditableMeshData> &p_data, real_t p_max_angle_degrees, const PackedInt32Array &p_faces);
	static int fill_vertices(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_verts, const Vector3 &p_facing);
	static int merge_vertices(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_verts, int p_mode);
	static int merge_by_distance(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_verts, real_t p_distance);
	static void split_faces(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_faces);
	static PackedInt32Array duplicate_faces(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_faces);
	static PackedInt32Array get_boundary_edges(const Ref<EditableMeshData> &p_data, const PackedInt32Array &p_faces);
	static PackedInt32Array get_non_manifold_edges(const Ref<EditableMeshData> &p_data);
};
