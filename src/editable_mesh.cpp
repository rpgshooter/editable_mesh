#include "editable_mesh.h"

#ifdef TOOLS_ENABLED
#include "editor/primitives.h"
#endif

#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/core/class_db.hpp>

void EditableMesh::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_mesh_data", "data"), &EditableMesh::set_mesh_data);
	ClassDB::bind_method(D_METHOD("get_mesh_data"), &EditableMesh::get_mesh_data);
	ClassDB::bind_method(D_METHOD("set_materials", "materials"), &EditableMesh::set_materials);
	ClassDB::bind_method(D_METHOD("get_materials"), &EditableMesh::get_materials);
	ClassDB::bind_method(D_METHOD("set_uv_scale", "scale"), &EditableMesh::set_uv_scale);
	ClassDB::bind_method(D_METHOD("get_uv_scale"), &EditableMesh::get_uv_scale);
	ClassDB::bind_method(D_METHOD("set_smooth_angle", "degrees"), &EditableMesh::set_smooth_angle);
	ClassDB::bind_method(D_METHOD("get_smooth_angle"), &EditableMesh::get_smooth_angle);
	ClassDB::bind_method(D_METHOD("set_mirror_axis", "axis", "enabled"), &EditableMesh::set_mirror_axis);
	ClassDB::bind_method(D_METHOD("get_mirror_axis", "axis"), &EditableMesh::get_mirror_axis);
	ClassDB::bind_method(D_METHOD("set_mirror_bisect", "enabled"), &EditableMesh::set_mirror_bisect);
	ClassDB::bind_method(D_METHOD("get_mirror_bisect"), &EditableMesh::get_mirror_bisect);
	ClassDB::bind_method(D_METHOD("set_mirror_merge_distance", "distance"), &EditableMesh::set_mirror_merge_distance);
	ClassDB::bind_method(D_METHOD("get_mirror_merge_distance"), &EditableMesh::get_mirror_merge_distance);
#ifdef TOOLS_ENABLED
	ClassDB::bind_method(D_METHOD("bake"), &EditableMesh::bake);
#endif

	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "mesh_data", PROPERTY_HINT_RESOURCE_TYPE, "EditableMeshData"), "set_mesh_data", "get_mesh_data");
	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "materials", PROPERTY_HINT_TYPE_STRING, vformat("%d/%d:Material", Variant::OBJECT, PROPERTY_HINT_RESOURCE_TYPE)), "set_materials", "get_materials");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "uv_scale", PROPERTY_HINT_RANGE, "0.01,100,0.01,or_greater"), "set_uv_scale", "get_uv_scale");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "smooth_angle", PROPERTY_HINT_RANGE, "0,180,0.1,degrees"), "set_smooth_angle", "get_smooth_angle");

	ADD_GROUP("Mirror", "mirror_");
	ADD_PROPERTYI(PropertyInfo(Variant::BOOL, "mirror_x"), "set_mirror_axis", "get_mirror_axis", 0);
	ADD_PROPERTYI(PropertyInfo(Variant::BOOL, "mirror_y"), "set_mirror_axis", "get_mirror_axis", 1);
	ADD_PROPERTYI(PropertyInfo(Variant::BOOL, "mirror_z"), "set_mirror_axis", "get_mirror_axis", 2);
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "mirror_bisect"), "set_mirror_bisect", "get_mirror_bisect");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "mirror_merge_distance", PROPERTY_HINT_RANGE, "0,1,0.0001,or_greater,suffix:m"), "set_mirror_merge_distance", "get_mirror_merge_distance");
}

EditableMesh::EditableMesh() {
	generated.instantiate();
	set_mesh(generated);
}

void EditableMesh::_notification(int p_what) {
#ifdef TOOLS_ENABLED
	if (p_what == NOTIFICATION_ENTER_TREE && mesh_data.is_null() && Engine::get_singleton()->is_editor_hint()) {
		Ref<EditableMeshData> data;
		data.instantiate();
		data->set_poly(em::primitives::cube(Vector3(1, 1, 1), 0));
		set_mesh_data(data);
	}
#endif
}

void EditableMesh::_validate_property(PropertyInfo &p_property) const {
	if (p_property.name == StringName("mesh")) {
		p_property.usage = PROPERTY_USAGE_NONE;
	}
}

void EditableMesh::set_mesh_data(const Ref<EditableMeshData> &p_data) {
	if (mesh_data == p_data) {
		return;
	}
	const Callable callback = callable_mp(this, &EditableMesh::_on_data_changed);
	if (mesh_data.is_valid() && mesh_data->is_connected("changed", callback)) {
		mesh_data->disconnect("changed", callback);
	}
	mesh_data = p_data;
	if (mesh_data.is_valid()) {
		mesh_data->connect("changed", callback);
	}
	rebuild();
}

void EditableMesh::set_materials(const Array &p_materials) {
	materials = p_materials;
	rebuild();
}

void EditableMesh::set_uv_scale(real_t p_scale) {
	uv_scale = p_scale;
	rebuild();
}

void EditableMesh::set_smooth_angle(real_t p_degrees) {
	smooth_angle = p_degrees;
	rebuild();
}

void EditableMesh::set_mirror_axis(int p_axis, bool p_enabled) {
	ERR_FAIL_INDEX(p_axis, 3);
	mirror[p_axis] = p_enabled;
	rebuild();
}

bool EditableMesh::get_mirror_axis(int p_axis) const {
	ERR_FAIL_INDEX_V(p_axis, 3, false);
	return mirror[p_axis];
}

void EditableMesh::set_mirror_bisect(bool p_enabled) {
	mirror_bisect = p_enabled;
	rebuild();
}

void EditableMesh::set_mirror_merge_distance(real_t p_distance) {
	mirror_merge_distance = p_distance;
	rebuild();
}

em::PolyMesh EditableMesh::get_mirrored_poly() const {
	em::PolyMesh result;
	if (mesh_data.is_valid()) {
		result = mesh_data->get_poly();
		for (int axis = 0; axis < 3; axis++) {
			if (mirror[axis]) {
				result.mirror(axis, mirror_merge_distance, mirror_bisect);
			}
		}
	}
	return result;
}

void EditableMesh::_on_data_changed() {
	rebuild();
}

void EditableMesh::rebuild() {
	if (get_mesh() != generated) {
		set_mesh(generated);
	}
	if (mesh_data.is_null()) {
		generated->clear_surfaces();
	} else if (is_mirrored()) {
		EditableMeshData::fill_array_mesh(generated, get_mirrored_poly(), uv_scale, smooth_angle, materials);
	} else {
		EditableMeshData::fill_array_mesh(generated, mesh_data->get_poly(), uv_scale, smooth_angle, materials);
	}
	update_gizmos();
}

#ifdef TOOLS_ENABLED
Ref<ArrayMesh> EditableMesh::bake() const {
	Ref<ArrayMesh> baked;
	baked.instantiate();
	EditableMeshData::fill_array_mesh(baked, get_mirrored_poly(), uv_scale, smooth_angle, materials);
	return baked;
}
#endif
