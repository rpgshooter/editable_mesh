#include "editable_mesh_editor_plugin.h"

#include <godot_cpp/classes/collision_shape3d.hpp>
#include <godot_cpp/classes/concave_polygon_shape3d.hpp>
#include <godot_cpp/classes/convex_polygon_shape3d.hpp>
#include <godot_cpp/classes/editor_file_system.hpp>
#include <godot_cpp/classes/editor_interface.hpp>
#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/resource_saver.hpp>
#include <godot_cpp/classes/shape3d.hpp>
#include <godot_cpp/classes/static_body3d.hpp>
#include <godot_cpp/classes/undo_redo.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

void EditableMeshEditorPlugin::bake_collision(bool p_trimesh) {
	EditableMesh *mesh = get_edited();
	Node *root = EditorInterface::get_singleton()->get_edited_scene_root();
	if (!mesh || data.is_null() || !root) {
		show_status("Nothing to bake: the node has no mesh data.");
		return;
	}
	const Ref<ArrayMesh> baked = mesh->bake();
	Ref<Shape3D> shape;
	if (p_trimesh) {
		shape = baked->create_trimesh_shape();
	} else {
		shape = baked->create_convex_shape(true, false);
	}
	if (shape.is_null()) {
		show_status("Collision bake failed: the mesh has no faces.", true);
		return;
	}
	StaticBody3D *body = memnew(StaticBody3D);
	body->set_name(String(mesh->get_name()) + (p_trimesh ? "TrimeshCollision" : "ConvexCollision"));
	CollisionShape3D *collision = memnew(CollisionShape3D);
	collision->set_name("CollisionShape3D");
	collision->set_shape(shape);
	body->add_child(collision);

	EditorUndoRedoManager *undo = get_undo_redo();
	undo->create_action(p_trimesh ? "Bake Trimesh Collision" : "Bake Convex Collision", UndoRedo::MERGE_DISABLE, mesh);
	undo->add_do_method(mesh, "add_child", body, true);
	undo->add_do_method(body, "set_owner", root);
	undo->add_do_method(collision, "set_owner", root);
	undo->add_do_reference(body);
	undo->add_undo_method(mesh, "remove_child", body);
	undo->commit_action(true);
	show_status(vformat("Baked %s under %s. It is a snapshot: bake again after editing.", body->get_name(), mesh->get_name()));
}

void EditableMeshEditorPlugin::_on_bake_menu(int p_id) {
	EditableMesh *mesh = get_edited();
	if (!mesh || data.is_null()) {
		show_status("Nothing to bake: the node has no mesh data.");
		return;
	}
	if (p_id == BAKE_SAVE_MESH) {
		save_dialog->set_current_file(String(mesh->get_name()).to_snake_case() + ".res");
		save_dialog->popup_file_dialog();
		return;
	}
	if (p_id == BAKE_TRIMESH_COLLISION || p_id == BAKE_CONVEX_COLLISION) {
		bake_collision(p_id == BAKE_TRIMESH_COLLISION);
		return;
	}

	Node *parent = mesh->get_parent();
	Node *root = EditorInterface::get_singleton()->get_edited_scene_root();
	if (!parent || !root || mesh == root) {
		show_status("Can't bake the scene root to a sibling; use Save Mesh As instead.");
		return;
	}
	MeshInstance3D *baked = memnew(MeshInstance3D);
	baked->set_name(String(mesh->get_name()) + "Baked");
	baked->set_mesh(mesh->bake());
	baked->set_transform(mesh->get_transform());
	const int surfaces = baked->get_mesh()->get_surface_count();
	for (int i = 0; i < surfaces && i < mesh->get_surface_override_material_count(); i++) {
		baked->set_surface_override_material(i, mesh->get_surface_override_material(i));
	}
	baked->set_material_override(mesh->get_material_override());

	EditorUndoRedoManager *undo = get_undo_redo();
	undo->create_action("Bake EditableMesh to MeshInstance3D", UndoRedo::MERGE_DISABLE, mesh);
	undo->add_do_method(parent, "add_child", baked, true);
	undo->add_do_method(parent, "move_child", baked, mesh->get_index() + 1);
	undo->add_do_method(baked, "set_owner", root);
	undo->add_do_reference(baked);
	undo->add_undo_method(parent, "remove_child", baked);
	undo->commit_action(true);
	show_status(vformat("Baked to %s.", baked->get_name()));
}

void EditableMeshEditorPlugin::_on_save_file_selected(const String &p_path) {
	EditableMesh *mesh = get_edited();
	if (!mesh) {
		return;
	}
	const Error err = ResourceSaver::get_singleton()->save(mesh->bake(), p_path);
	if (err != OK) {
		UtilityFunctions::push_error("EditableMesh: failed to save mesh to ", p_path, " (error ", int(err), ").");
		show_status("Saving failed. See the Output panel.", true);
		return;
	}
	EditorInterface::get_singleton()->get_resource_filesystem()->update_file(p_path);
	show_status("Saved " + p_path);
}
