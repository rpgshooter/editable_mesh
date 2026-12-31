#pragma once

#include "selection.h"

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/variant/rid.hpp>

using namespace godot;

namespace em::editor {

struct Hover {
	int vert = -1;
	ops::EdgeRef edge = { -1, -1 };
	int face = -1;

	bool operator==(const Hover &p_other) const {
		return vert == p_other.vert && edge.a == p_other.edge.a && edge.b == p_other.edge.b && face == p_other.face;
	}
	bool operator!=(const Hover &p_other) const { return !(*this == p_other); }
};

class Overlay {
	RID instance;
	RID highlight_instance;
	Ref<ArrayMesh> mesh;
	Ref<ArrayMesh> highlight_mesh;
	EdgeTable edge_table;
	Ref<ShaderMaterial> face_material;
	Ref<ShaderMaterial> line_material;
	Ref<ShaderMaterial> point_material;
	Ref<ShaderMaterial> highlight_line_material;
	Ref<ShaderMaterial> highlight_point_material;
	bool xray = false;
	std::vector<Vector3> preview;
	std::vector<Vector3> preview_points;

	void ensure_materials();

public:
	~Overlay();

	void attach(const RID &p_scenario);
	void detach();
	bool is_attached() const { return instance.is_valid(); }

	void set_transform(const Transform3D &p_transform);
	void set_xray(bool p_xray);
	void set_preview(std::vector<Vector3> p_segments, std::vector<Vector3> p_points = {}) {
		preview = std::move(p_segments);
		preview_points = std::move(p_points);
	}
	void update(const PolyMesh &p_mesh, SelectMode p_mode, const Selection &p_selection, const Hover &p_hover);
	void update_highlight(const PolyMesh &p_mesh, SelectMode p_mode, const Selection &p_selection, const Hover &p_hover);
};

} // namespace em::editor
