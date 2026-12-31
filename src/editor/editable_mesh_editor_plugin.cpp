#include "editable_mesh_editor_plugin.h"
#include "snapshot_change.h"

#include <godot_cpp/classes/editor_interface.hpp>
#include <godot_cpp/classes/editor_toaster.hpp>
#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#include <godot_cpp/classes/undo_redo.hpp>
#include <godot_cpp/classes/world3d.hpp>
#include <godot_cpp/core/class_db.hpp>

using em::editor::SelectMode;

void EditableMeshEditorPlugin::_bind_methods() {
}

String EditableMeshEditorPlugin::_get_plugin_name() const {
	return "EditableMesh";
}

bool EditableMeshEditorPlugin::_handles(Object *p_object) const {
	return Object::cast_to<EditableMesh>(p_object) != nullptr;
}

EditableMesh *EditableMeshEditorPlugin::get_edited() const {
	if (node_id.is_null()) {
		return nullptr;
	}
	return Object::cast_to<EditableMesh>(ObjectDB::get_instance(node_id));
}

void EditableMeshEditorPlugin::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE:
			build_ui();
			set_process(false);
			break;
		case NOTIFICATION_EXIT_TREE:
			release();
			free_ui();
			break;
		default:
			break;
	}
}

void EditableMeshEditorPlugin::_edit(Object *p_object) {
	EditableMesh *mesh = Object::cast_to<EditableMesh>(p_object);
	if (mesh && ObjectID(mesh->get_instance_id()) == node_id) {
		return;
	}
	release();
	if (!mesh) {
		return;
	}
	node_id = ObjectID(mesh->get_instance_id());
	mode = SelectMode::OBJECT;
	selection.clear();
	bind_data();
	sync_mode_buttons();
}

void EditableMeshEditorPlugin::_make_visible(bool p_visible) {
	if (toolbar) {
		toolbar->set_visible(p_visible);
	}
	if (!p_visible) {
		if (modal.is_active()) {
			modal_cancel();
		}
		overlay.detach();
		set_process(false);
		return;
	}
	EditableMesh *mesh = get_edited();
	if (mesh && mesh->is_inside_tree()) {
		overlay.attach(mesh->get_world_3d()->get_scenario());
		overlay.set_xray(xray);
		last_global = mesh->get_global_transform();
		overlay.set_transform(last_global);
		picker_dirty = true;
		refresh_overlay();
	}
	set_process(true);
}

void EditableMeshEditorPlugin::release() {
	if (modal.is_active()) {
		modal_cancel();
	}
	unbind_data();
	overlay.detach();
	node_id = ObjectID();
	selection.clear();
	hover = em::editor::Hover();
	lmb_down = false;
	box_active = false;
	pending_key = 0;
}

void EditableMeshEditorPlugin::bind_data() {
	unbind_data();
	EditableMesh *mesh = get_edited();
	if (!mesh) {
		return;
	}
	data = mesh->get_mesh_data();
	if (data.is_valid()) {
		data->connect("changed", callable_mp(this, &EditableMeshEditorPlugin::_on_data_changed));
	}
	picker_dirty = true;
	refresh_overlay();
}

void EditableMeshEditorPlugin::unbind_data() {
	if (data.is_valid()) {
		const Callable callback = callable_mp(this, &EditableMeshEditorPlugin::_on_data_changed);
		if (data->is_connected("changed", callback)) {
			data->disconnect("changed", callback);
		}
	}
	data.unref();
}

void EditableMeshEditorPlugin::_process(double p_delta) {
	EditableMesh *mesh = get_edited();
	if (!mesh) {
		return;
	}
	if (mesh->get_mesh_data() != data) {
		if (modal.is_active()) {
			modal.end();
		}
		selection.clear();
		bind_data();
	}
	if (mesh->is_inside_tree()) {
		const Transform3D global = mesh->get_global_transform();
		if (global != last_global) {
			last_global = global;
			overlay.set_transform(global);
			picker_dirty = true;
			update_size_text();
			update_overlays();
		}
	}
}

void EditableMeshEditorPlugin::_on_data_changed() {
	picker_dirty = true;
	if (!modal.is_active() && data.is_valid()) {
		selection.validate(data->get_poly());
	}
	refresh_overlay();
}

void EditableMeshEditorPlugin::refresh_overlay() {
	if (data.is_valid()) {
		overlay.update(data->get_poly(), mode, selection, hover);
	} else {
		overlay.update(em::PolyMesh(), SelectMode::OBJECT, selection, hover);
	}
	update_size_text();
	update_overlays();
}

void EditableMeshEditorPlugin::update_size_text() {
	size_text = String();
	const EditableMesh *mesh = get_edited();
	if (!mesh || data.is_null() || mode == SelectMode::OBJECT || selection.is_empty(mode)) {
		return;
	}
	const em::PolyMesh &poly = data->get_poly();
	AABB box;
	bool first = true;
	for (int vertex : selection.affected_vertices(mode, poly)) {
		if (vertex >= int(poly.verts.size())) {
			continue;
		}
		if (first) {
			box.position = poly.verts[vertex];
			first = false;
		} else {
			box.expand_to(poly.verts[vertex]);
		}
	}
	const Vector3 scale = last_global.basis.get_scale().abs();
	auto describe = [&](const Vector3 &p_size) {
		const Vector3 size = p_size * scale;
		return String::num(size.x, 3) + " x " + String::num(size.y, 3) + " x " + String::num(size.z, 3) + " m";
	};
	size_text = "Selection: " + describe(box.size) + "    Mesh: " + describe(mesh->get_aabb().size);
}

void EditableMeshEditorPlugin::refresh_highlight() {
	if (data.is_valid()) {
		overlay.update_highlight(data->get_poly(), mode, selection, hover);
	}
	update_overlays();
}

void EditableMeshEditorPlugin::ensure_picker() {
	EditableMesh *mesh = get_edited();
	if (picker_dirty && mesh && data.is_valid() && mesh->is_inside_tree()) {
		picker.rebuild(data->get_poly(), mesh->get_global_transform());
		picker_dirty = false;
	}
}

void EditableMeshEditorPlugin::show_status(const String &p_message, bool p_failed) {
	EditorInterface::get_singleton()->get_editor_toaster()->push_toast(p_message, p_failed ? EditorToaster::SEVERITY_WARNING : EditorToaster::SEVERITY_INFO);
}

void EditableMeshEditorPlugin::commit_snapshot(const String &p_name, const Dictionary &p_before) {
	EditorUndoRedoManager *undo = get_undo_redo();
	undo->create_action(p_name, UndoRedo::MERGE_DISABLE, get_edited());
	add_data_change(data, p_before, data->get_snapshot());
	undo->commit_action(false);
}

void EditableMeshEditorPlugin::add_data_change(const Ref<EditableMeshData> &p_data, const Dictionary &p_before, const Dictionary &p_after) {
	const Dictionary change = em::make_change(p_before, p_after);
	if (change.is_empty()) {
		return;
	}
	EditorUndoRedoManager *undo = get_undo_redo();
	undo->add_do_method(p_data.ptr(), "apply_change", change, true);
	undo->add_undo_method(p_data.ptr(), "apply_change", change, false);
}

void EditableMeshEditorPlugin::set_mode(SelectMode p_mode) {
	if (modal.is_active()) {
		modal_cancel();
	}
	if (p_mode != SelectMode::OBJECT && data.is_null()) {
		show_status("This EditableMesh has no mesh data. Use Primitive to create one.");
		p_mode = SelectMode::OBJECT;
	}
	if (data.is_valid() && p_mode != mode) {
		const em::PolyMesh &poly = data->get_poly();
		if (p_mode == SelectMode::VERTEX && mode != SelectMode::OBJECT) {
			const std::vector<int> verts = selection.affected_vertices(mode, poly);
			selection.clear();
			selection.verts.insert(verts.begin(), verts.end());
		} else if (p_mode == SelectMode::EDGE && mode == SelectMode::FACE) {
			std::set<uint64_t> edges;
			for (int f : selection.faces) {
				const std::vector<int> &loop = poly.faces[f].verts;
				for (size_t i = 0; i < loop.size(); i++) {
					edges.insert(em::edge_key(loop[i], loop[(i + 1) % loop.size()]));
				}
			}
			selection.clear();
			selection.edges = edges;
		}
	}
	mode = p_mode;
	if (mode != SelectMode::OBJECT) {
		last_element_mode = mode;
	}
	hover = em::editor::Hover();
	sync_mode_buttons();
	refresh_overlay();
}
