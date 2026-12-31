#include "editable_mesh_editor_plugin.h"
#include "mesh_import.h"

#include <godot_cpp/classes/editor_interface.hpp>
#include <godot_cpp/classes/editor_selection.hpp>
#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/skin.hpp>
#include <godot_cpp/classes/undo_redo.hpp>

namespace {

MeshInstance3D *as_convertible(Object *p_object) {
	MeshInstance3D *node = Object::cast_to<MeshInstance3D>(p_object);
	Node *root = EditorInterface::get_singleton()->get_edited_scene_root();
	if (!node || !root || node == root || Object::cast_to<EditableMesh>(node)) {
		return nullptr;
	}
	const bool editable = node->get_owner() == root && node->get_scene_file_path().is_empty();
	return editable && node->get_mesh().is_valid() && node->get_skin().is_null() ? node : nullptr;
}

EditableMesh *convert_node(MeshInstance3D *p_node) {
	const Ref<Mesh> source = p_node->get_mesh();
	const em::PolyMesh poly = em::from_mesh(source);
	if (poly.faces.empty()) {
		return nullptr;
	}
	Ref<EditableMeshData> data;
	data.instantiate();
	data->set_poly(poly);
	Array materials;
	for (int32_t surface = 0; surface < source->get_surface_count(); surface++) {
		const Ref<Material> replaced = p_node->get_surface_override_material(surface);
		materials.append(replaced.is_valid() ? replaced : source->surface_get_material(surface));
	}

	EditableMesh *converted = memnew(EditableMesh);
	converted->set_name(p_node->get_name());
	converted->set_script(p_node->get_script());
	const TypedArray<Dictionary> properties = p_node->get_property_list();
	for (int64_t i = 0; i < properties.size(); i++) {
		const Dictionary property = properties[i];
		const String name = property["name"];
		if (!(int64_t(property["usage"]) & PROPERTY_USAGE_STORAGE) || name == "mesh" || name == "script" || name.begins_with("surface_material_override/")) {
			continue;
		}
		converted->set(name, p_node->get(name));
	}
	converted->set_materials(materials);
	converted->set_mesh_data(data);

	const TypedArray<Dictionary> signals = p_node->get_signal_list();
	for (int64_t i = 0; i < signals.size(); i++) {
		const StringName name = Dictionary(signals[i])["name"];
		const TypedArray<Dictionary> connections = p_node->get_signal_connection_list(name);
		for (int64_t c = 0; c < connections.size(); c++) {
			const Dictionary connection = connections[c];
			const int64_t flags = connection["flags"];
			if (flags & Object::CONNECT_PERSIST) {
				converted->connect(name, connection["callable"], flags);
			}
		}
	}
	return converted;
}

} // namespace

void EditableMeshContextMenu::_popup_menu(const PackedStringArray &p_paths) {
	Node *root = EditorInterface::get_singleton()->get_edited_scene_root();
	for (int64_t i = 0; root && i < p_paths.size(); i++) {
		if (as_convertible(root->get_node_or_null(NodePath(p_paths[i])))) {
			add_context_menu_item("Convert to EditableMesh", convert);
			return;
		}
	}
}

void EditableMeshEditorPlugin::_on_context_convert(const Array &p_nodes) {
	convert_selected_nodes();
}

void EditableMeshEditorPlugin::_on_node_selection_changed() {
	bool found = false;
	const TypedArray<Node> nodes = EditorInterface::get_singleton()->get_selection()->get_selected_nodes();
	for (int64_t i = 0; i < nodes.size() && !found; i++) {
		found = as_convertible(nodes[i]) != nullptr;
	}
	convert_button->set_visible(found);
}

void EditableMeshEditorPlugin::convert_selected_nodes() {
	EditorSelection *node_selection = EditorInterface::get_singleton()->get_selection();
	const TypedArray<Node> nodes = node_selection->get_selected_nodes();
	std::vector<std::pair<MeshInstance3D *, EditableMesh *>> pairs;
	for (int64_t i = 0; i < nodes.size(); i++) {
		MeshInstance3D *node = as_convertible(nodes[i]);
		EditableMesh *converted = node ? convert_node(node) : nullptr;
		if (converted) {
			pairs.push_back({ node, converted });
		}
	}
	if (pairs.empty()) {
		show_status("Nothing converted: the mesh has no triangles.");
		return;
	}
	EditorUndoRedoManager *undo = get_undo_redo();
	undo->create_action("Convert to EditableMesh", UndoRedo::MERGE_DISABLE, EditorInterface::get_singleton()->get_edited_scene_root());
	for (const auto &pair : pairs) {
		undo->add_do_method(pair.first, "replace_by", pair.second, true);
		undo->add_do_reference(pair.second);
		undo->add_undo_method(pair.second, "replace_by", pair.first, true);
		undo->add_undo_reference(pair.first);
	}
	undo->commit_action(true);
	node_selection->clear();
	for (const auto &pair : pairs) {
		node_selection->add_node(pair.second);
	}
	show_status(pairs.size() == 1 ? vformat("Converted %s. The original UVs are not kept.", pairs[0].second->get_name()) : vformat("Converted %d nodes. The original UVs are not kept.", int(pairs.size())));
}
