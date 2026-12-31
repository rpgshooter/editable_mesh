#pragma once

#include "editable_mesh_data.h"

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>

using namespace godot;

class EditableMesh : public MeshInstance3D {
	GDCLASS(EditableMesh, MeshInstance3D);

	Ref<EditableMeshData> mesh_data;
	Ref<ArrayMesh> generated;
	Array materials;
	real_t uv_scale = 1.0;
	real_t smooth_angle = 0.0;
	bool mirror[3] = { false, false, false };
	bool mirror_bisect = true;
	real_t mirror_merge_distance = 0.001;

	void _on_data_changed();

protected:
	static void _bind_methods();
	void _notification(int p_what);
	void _validate_property(PropertyInfo &p_property) const;

public:
	EditableMesh();

	void set_mesh_data(const Ref<EditableMeshData> &p_data);
	Ref<EditableMeshData> get_mesh_data() const { return mesh_data; }

	void set_materials(const Array &p_materials);
	Array get_materials() const { return materials; }

	void set_uv_scale(real_t p_scale);
	real_t get_uv_scale() const { return uv_scale; }

	void set_smooth_angle(real_t p_degrees);
	real_t get_smooth_angle() const { return smooth_angle; }

	void set_mirror_axis(int p_axis, bool p_enabled);
	bool get_mirror_axis(int p_axis) const;
	bool is_mirrored() const { return mirror[0] || mirror[1] || mirror[2]; }
	void set_mirror_bisect(bool p_enabled);
	bool get_mirror_bisect() const { return mirror_bisect; }
	void set_mirror_merge_distance(real_t p_distance);
	real_t get_mirror_merge_distance() const { return mirror_merge_distance; }
	em::PolyMesh get_mirrored_poly() const;

	void rebuild();
#ifdef TOOLS_ENABLED
	Ref<ArrayMesh> bake() const;
#endif
};
