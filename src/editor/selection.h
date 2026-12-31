#pragma once

#include "edge_table.h"
#include "mesh_ops.h"
#include "../poly_mesh.h"

#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/variant/rect2.hpp>
#include <godot_cpp/variant/transform3d.hpp>
#include <godot_cpp/variant/vector2.hpp>

#include <set>
#include <vector>

using namespace godot;

namespace em::editor {

enum class SelectMode {
	OBJECT,
	VERTEX,
	EDGE,
	FACE,
};

struct Selection {
	std::set<int> verts;
	std::set<uint64_t> edges;
	std::set<int> faces;

	void clear() {
		verts.clear();
		edges.clear();
		faces.clear();
	}
	bool is_empty(SelectMode p_mode) const;
	void validate(const PolyMesh &p_mesh);
	std::vector<int> affected_vertices(SelectMode p_mode, const PolyMesh &p_mesh) const;
	std::vector<ops::EdgeRef> edge_refs() const;
	void set_edges(const std::vector<ops::EdgeRef> &p_edges);
	void select_all(SelectMode p_mode, const PolyMesh &p_mesh);

	std::vector<int> selected_faces(SelectMode p_mode, const PolyMesh &p_mesh) const;
	std::vector<ops::EdgeRef> selected_edges(SelectMode p_mode, const PolyMesh &p_mesh) const;
	void set_from_vertices(SelectMode p_mode, const PolyMesh &p_mesh, const std::vector<int> &p_verts);
	void set_faces(SelectMode p_mode, const PolyMesh &p_mesh, const std::vector<int> &p_faces);

	void invert(SelectMode p_mode, const PolyMesh &p_mesh);
	void grow(SelectMode p_mode, const PolyMesh &p_mesh);
	void shrink(SelectMode p_mode, const PolyMesh &p_mesh);
	void select_linked(SelectMode p_mode, const PolyMesh &p_mesh, const std::vector<int> &p_seed_verts, bool p_extend);
};

std::vector<ops::EdgeRef> edge_loop(const PolyMesh &p_mesh, const ops::EdgeRef &p_edge);
std::vector<ops::EdgeRef> edge_ring(const PolyMesh &p_mesh, const ops::EdgeRef &p_edge, std::vector<int> *r_faces = nullptr);

class Picker {
	std::vector<Vector3> world_verts;
	std::vector<Vector3> tris;
	std::vector<int> tri_face;
	const PolyMesh *mesh = nullptr;
	EdgeTable edge_table;

	bool is_occluded(const Camera3D *p_camera, const Vector3 &p_point) const;
	bool ray_hit(const Vector3 &p_origin, const Vector3 &p_dir, real_t p_max_t, int *r_face, real_t *r_t) const;

public:
	void rebuild(const PolyMesh &p_mesh, const Transform3D &p_to_world);
	const std::vector<Vector3> &get_world_verts() const { return world_verts; }

	int pick_vertex(const Camera3D *p_camera, const Vector2 &p_mouse, real_t p_radius, bool p_xray, const std::vector<char> *p_ignored = nullptr) const;
	bool pick_edge(const Camera3D *p_camera, const Vector2 &p_mouse, real_t p_radius, bool p_xray, ops::EdgeRef &r_edge) const;
	int pick_face(const Camera3D *p_camera, const Vector2 &p_mouse, Vector3 *r_position = nullptr) const;
	bool nearest_face_edge(const Camera3D *p_camera, const Vector2 &p_mouse, int p_face, ops::EdgeRef &r_edge) const;
	void box_select(const Camera3D *p_camera, const Rect2 &p_rect, SelectMode p_mode, bool p_xray, Selection &r_selection, bool p_deselect) const;
};

} // namespace em::editor
