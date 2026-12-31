#include "editable_mesh_editor_plugin.h"

#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#include <godot_cpp/classes/popup_menu.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/undo_redo.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <algorithm>
#include <iterator>

using em::editor::SelectMode;

namespace {

struct PrototypeMaterial {
	const char *label;
	const char *path;
};

const PrototypeMaterial PROTOTYPE_MATERIALS[] = {
	{ "Gray", "res://addons/editable_mesh/materials/prototype_gray.tres" },
	{ "Dark", "res://addons/editable_mesh/materials/prototype_dark.tres" },
	{ "Orange", "res://addons/editable_mesh/materials/prototype_orange.tres" },
	{ "Blue", "res://addons/editable_mesh/materials/prototype_blue.tres" },
	{ "Green", "res://addons/editable_mesh/materials/prototype_green.tres" },
	{ "Red", "res://addons/editable_mesh/materials/prototype_red.tres" },
};

} // namespace

void EditableMeshEditorPlugin::build_prototype_submenu() {
	prototype_submenu = memnew(PopupMenu);
	for (int index = 0; index < int(std::size(PROTOTYPE_MATERIALS)); index++) {
		prototype_submenu->add_item(PROTOTYPE_MATERIALS[index].label, MATERIAL_PROTOTYPE_BASE + index);
	}
	prototype_submenu->connect("id_pressed", callable_mp(this, &EditableMeshEditorPlugin::_on_material_menu));
	material_menu->get_popup()->add_child(prototype_submenu);
}

void EditableMeshEditorPlugin::apply_prototype_material(int p_index) {
	EditableMesh *mesh = get_edited();
	if (data.is_null()) {
		show_status("This EditableMesh has no mesh data. Use Primitive to create one.");
		return;
	}
	const Ref<Material> material = ResourceLoader::get_singleton()->load(PROTOTYPE_MATERIALS[p_index].path);
	if (material.is_null()) {
		show_status(vformat("Missing file: %s", PROTOTYPE_MATERIALS[p_index].path), true);
		return;
	}
	const Array materials_before = mesh->get_materials();
	Array materials = materials_before.duplicate();
	const Dictionary before = data->get_snapshot();
	Dictionary after = before;

	if (mode == SelectMode::OBJECT) {
		if (materials.is_empty()) {
			materials.append(material);
		} else {
			materials[0] = material;
		}
	} else {
		const em::PolyMesh &poly = data->get_poly();
		const std::vector<int> faces = selection.selected_faces(mode, poly);
		if (faces.empty()) {
			show_status("Select faces to assign the material to.");
			return;
		}
		int slot = int(materials.find(material));
		if (slot < 0) {
			slot = std::max(1, int(materials.size()));
			for (const em::Face &face : poly.faces) {
				slot = std::max(slot, face.material + 1);
			}
			materials.resize(slot + 1);
			materials[slot] = material;
		}
		PackedInt32Array face_materials = before["face_materials"];
		for (int face : faces) {
			face_materials.set(face, slot);
		}
		after = before.duplicate();
		after["face_materials"] = face_materials;
	}

	EditorUndoRedoManager *undo = get_undo_redo();
	undo->create_action("Assign Prototype Material", UndoRedo::MERGE_DISABLE, mesh);
	undo->add_do_method(mesh, "set_materials", materials);
	undo->add_undo_method(mesh, "set_materials", materials_before);
	if (mode != SelectMode::OBJECT) {
		add_data_change(data, before, after);
	}
	undo->commit_action(true);
	show_status(vformat("Material set: Prototype %s.", PROTOTYPE_MATERIALS[p_index].label));
}

void EditableMeshEditorPlugin::_on_material_about_to_popup() {
	EditableMesh *mesh = get_edited();
	PopupMenu *popup = material_menu->get_popup();
	popup->clear();
	if (!mesh) {
		return;
	}
	popup->add_submenu_node_item("Prototype Grid", prototype_submenu);
	popup->add_item("Texture Position...", MATERIAL_TEXTURE_POSITION);
	popup->add_separator();
	const Array materials = mesh->get_materials();
	const int slots = std::max(1, int(materials.size()));
	auto slot_name = [&](int i) {
		if (i >= materials.size()) {
			return String("(no material in slot)");
		}
		const Ref<Material> material = materials[i];
		if (material.is_null()) {
			return String("(empty)");
		}
		const String name = material->get_name();
		if (!name.is_empty()) {
			return name;
		}
		const String path = material->get_path();
		return path.is_empty() ? material->get_class() : path.get_file();
	};
	for (int i = 0; i < slots; i++) {
		popup->add_item(vformat("Assign slot %d: %s", i, slot_name(i)), MATERIAL_ASSIGN_BASE + i);
	}
	popup->add_separator();
	for (int i = 0; i < slots; i++) {
		popup->add_item(vformat("Select slot %d", i), MATERIAL_SELECT_BASE + i);
	}
	popup->add_separator();
	for (int i = 0; i < slots; i++) {
		popup->add_item(vformat("Deselect slot %d", i), MATERIAL_DESELECT_BASE + i);
	}
	popup->add_separator();
	popup->add_item("Add Material Slot", MATERIAL_ADD_SLOT);
	if (materials.size() > 0) {
		popup->add_item("Remove Last Slot", MATERIAL_REMOVE_SLOT);
	}
}

void EditableMeshEditorPlugin::_on_material_menu(int p_id) {
	EditableMesh *mesh = get_edited();
	if (!mesh) {
		return;
	}
	if (p_id == MATERIAL_ADD_SLOT || p_id == MATERIAL_REMOVE_SLOT) {
		const Array before = mesh->get_materials();
		Array after = before.duplicate();
		if (p_id == MATERIAL_ADD_SLOT) {
			after.append(Ref<Material>());
		} else {
			after.remove_at(after.size() - 1);
		}
		EditorUndoRedoManager *undo = get_undo_redo();
		undo->create_action(p_id == MATERIAL_ADD_SLOT ? "Add Material Slot" : "Remove Material Slot", UndoRedo::MERGE_DISABLE, mesh);
		undo->add_do_method(mesh, "set_materials", after);
		undo->add_undo_method(mesh, "set_materials", before);
		undo->commit_action(true);
		show_status(p_id == MATERIAL_ADD_SLOT ? "Slot added: set its material in the Inspector (Materials array)." : "Last slot removed; faces using it keep their index.");
		return;
	}
	if (p_id == MATERIAL_TEXTURE_POSITION) {
		open_texture_dialog();
		return;
	}
	if (p_id >= MATERIAL_PROTOTYPE_BASE) {
		apply_prototype_material(p_id - MATERIAL_PROTOTYPE_BASE);
		return;
	}
	if (data.is_null() || mode == SelectMode::OBJECT) {
		show_status("Switch to Vertex, Edge or Face mode first.");
		return;
	}
	const em::PolyMesh &poly = data->get_poly();
	if (p_id >= MATERIAL_DESELECT_BASE) {
		const int slot = p_id - MATERIAL_DESELECT_BASE;
		std::vector<int> keep;
		for (int f : selection.selected_faces(mode, poly)) {
			if (poly.faces[f].material != slot) {
				keep.push_back(f);
			}
		}
		selection.set_faces(mode, poly, keep);
		refresh_overlay();
		return;
	}
	if (p_id >= MATERIAL_SELECT_BASE) {
		const int slot = p_id - MATERIAL_SELECT_BASE;
		std::vector<int> faces = selection.selected_faces(mode, poly);
		for (int f = 0; f < int(poly.faces.size()); f++) {
			if (poly.faces[f].material == slot) {
				faces.push_back(f);
			}
		}
		selection.set_faces(mode, poly, faces);
		refresh_overlay();
		return;
	}
	const int slot = p_id - MATERIAL_ASSIGN_BASE;
	const std::vector<int> faces = selection.selected_faces(mode, poly);
	if (faces.empty()) {
		show_status("Select faces to assign the material to.");
		return;
	}
	const Dictionary before = data->get_snapshot();
	em::ops::set_face_material(data->edit_poly(), faces, slot);
	data->notify_changed();
	commit_snapshot("Assign Material", before);
	show_status(vformat("%d faces set to material slot %d.", int(faces.size()), slot));
}
