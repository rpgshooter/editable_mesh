#include "editable_mesh_editor_plugin.h"

#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#include <godot_cpp/classes/undo_redo.hpp>

void EditableMeshEditorPlugin::_on_mirror_about_to_popup() {
	const EditableMesh *mesh = get_edited();
	if (!mesh) {
		return;
	}
	for (int axis = 0; axis < 3; axis++) {
		mirror_submenu->set_item_checked(mirror_submenu->get_item_index(MIRROR_X + axis), mesh->get_mirror_axis(axis));
	}
	mirror_submenu->set_item_disabled(mirror_submenu->get_item_index(MIRROR_APPLY), !mesh->is_mirrored());
}

void EditableMeshEditorPlugin::_on_mirror_menu(int p_id) {
	EditableMesh *mesh = get_edited();
	if (!mesh || data.is_null()) {
		return;
	}
	if (modal.is_active()) {
		modal_cancel();
	}
	EditorUndoRedoManager *undo = get_undo_redo();
	if (p_id != MIRROR_APPLY) {
		const bool enabled = mesh->get_mirror_axis(p_id);
		undo->create_action("Mirror", UndoRedo::MERGE_DISABLE, mesh);
		undo->add_do_method(mesh, "set_mirror_axis", p_id, !enabled);
		undo->add_undo_method(mesh, "set_mirror_axis", p_id, enabled);
		undo->commit_action(true);
		return;
	}
	Ref<EditableMeshData> applied;
	applied.instantiate();
	applied->set_poly(mesh->get_mirrored_poly());
	selection.clear();
	vert_history.clear();
	undo->create_action("Apply Mirror", UndoRedo::MERGE_DISABLE, mesh);
	add_data_change(data, data->get_snapshot(), applied->get_snapshot());
	for (int axis = 0; axis < 3; axis++) {
		undo->add_do_method(mesh, "set_mirror_axis", axis, false);
		undo->add_undo_method(mesh, "set_mirror_axis", axis, mesh->get_mirror_axis(axis));
	}
	undo->commit_action(true);
}
