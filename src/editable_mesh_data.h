#pragma once

#include "poly_mesh.h"

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/transform3d.hpp>
#include <godot_cpp/variant/typed_array.hpp>

using namespace godot;

class EditableMeshData : public Resource {
	GDCLASS(EditableMeshData, Resource);

	em::PolyMesh poly;

protected:
	static void _bind_methods();

public:
	const em::PolyMesh &get_poly() const { return poly; }

	Dictionary get_snapshot() const;
	void set_snapshot(const Dictionary &p_snapshot);

	int get_vertex_count() const { return int(poly.verts.size()); }
	int get_face_count() const { return int(poly.faces.size()); }

	static void fill_array_mesh(const Ref<ArrayMesh> &r_mesh, const em::PolyMesh &p_poly, real_t p_uv_scale, real_t p_smooth_angle_degrees, const Array &p_materials);

#ifdef TOOLS_ENABLED
	em::PolyMesh &edit_poly() { return poly; }
	void set_poly(const em::PolyMesh &p_poly);
	void notify_changed() { emit_changed(); }
	Dictionary get_change_from(const Dictionary &p_before) const;
	void apply_change(const Dictionary &p_change, bool p_forward);

	int get_edge_count() const;

	Vector3 get_vertex(int p_index) const;
	void set_vertex(int p_index, const Vector3 &p_position);
	PackedVector3Array get_vertices() const;
	PackedInt32Array get_face_vertices(int p_face) const;
	int get_face_material(int p_face) const;
	Dictionary get_face_texture(int p_face) const;
	Vector3 get_face_normal(int p_face) const;
	Vector3 get_face_center(int p_face) const;
	PackedInt32Array get_edges() const;

	bool is_closed_manifold() const { return poly.is_closed_manifold(); }
	String validate() const;

	Ref<ArrayMesh> build_array_mesh(real_t p_uv_scale, real_t p_smooth_angle_degrees, const Array &p_materials) const;
#endif
};
