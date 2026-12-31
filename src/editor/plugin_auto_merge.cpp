#include "editable_mesh_editor_plugin.h"
#include "plugin_constants.h"

#include <godot_cpp/classes/editor_interface.hpp>

#include <algorithm>

using em::editor::AUTO_MERGE_DISTANCE;
using em::editor::ModalTransform;
using em::editor::VERTEX_PICK_RADIUS;

void EditableMeshEditorPlugin::begin_auto_merge() {
	const em::PolyMesh &poly = data->get_poly();
	merge_picker.rebuild(poly, get_edited()->get_global_transform());
	merge_ignored.assign(poly.verts.size(), 0);
	for (int v : modal_verts) {
		merge_ignored[v] = 1;
	}
	if (modal_op == ModalOp::TRANSFORM) {
		return;
	}
	// Extruded and duplicated vertices start on top of the originals.
	std::set<Vector3> starts(modal_original.begin(), modal_original.end());
	for (size_t v = 0; v < poly.verts.size(); v++) {
		if (starts.count(poly.verts[v])) {
			merge_ignored[v] = 1;
		}
	}
}

void EditableMeshEditorPlugin::snap_to_vertex(Camera3D *p_camera) {
	const Vector3 moved = modal.get_moved_anchor();
	if (modal.get_kind() != ModalTransform::TRANSLATE || p_camera->is_position_behind(moved)) {
		return;
	}
	const real_t radius = VERTEX_PICK_RADIUS * EditorInterface::get_singleton()->get_editor_scale();
	const int target = merge_picker.pick_vertex(p_camera, p_camera->unproject_position(moved), radius, xray, &merge_ignored);
	if (target >= 0) {
		modal.move_anchor_to(merge_picker.get_world_verts()[target], AUTO_MERGE_DISTANCE);
	}
}

int EditableMeshEditorPlugin::finish_auto_merge() {
	std::vector<int> verts = modal_verts;
	const int merged = em::ops::merge_onto_others(data->edit_poly(), verts, AUTO_MERGE_DISTANCE);
	if (merged == 0) {
		return 0;
	}
	std::sort(verts.begin(), verts.end());
	verts.erase(std::unique(verts.begin(), verts.end()), verts.end());
	selection.set_from_vertices(mode, data->get_poly(), verts);
	vert_history.clear();
	data->notify_changed();
	return merged;
}
