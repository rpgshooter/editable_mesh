#include "editable_mesh_editor_plugin.h"
#include "primitives.h"

#include <godot_cpp/classes/editor_undo_redo_manager.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/undo_redo.hpp>

SpinBox *EditableMeshEditorPlugin::add_spin(const String &p_key, const String &p_label, double p_min, double p_max, double p_step, double p_value) {
	Label *label = memnew(Label);
	label->set_text(p_label);
	primitive_grid->add_child(label);
	SpinBox *spin = memnew(SpinBox);
	spin->set_min(p_min);
	spin->set_max(p_max);
	spin->set_step(p_step);
	spin->set_value(p_value);
	spin->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	primitive_grid->add_child(spin);
	primitive_fields[p_key] = spin;
	return spin;
}

double EditableMeshEditorPlugin::field_value(const String &p_key) const {
	auto it = primitive_fields.find(p_key);
	if (it == primitive_fields.end()) {
		return 0.0;
	}
	if (SpinBox *spin = Object::cast_to<SpinBox>(it->second)) {
		return spin->get_value();
	}
	if (CheckBox *check = Object::cast_to<CheckBox>(it->second)) {
		return check->is_pressed() ? 1.0 : 0.0;
	}
	return 0.0;
}

void EditableMeshEditorPlugin::_on_primitive_menu(int p_id) {
	if (!get_edited() || !primitive_dialog) {
		return;
	}
	primitive_pending = PrimitiveId(p_id);
	while (primitive_grid->get_child_count() > 0) {
		Node *child = primitive_grid->get_child(0);
		primitive_grid->remove_child(child);
		child->queue_free();
	}
	primitive_fields.clear();

	switch (primitive_pending) {
		case PRIMITIVE_CUBE:
			primitive_dialog->set_title("Replace with Cube");
			add_spin("size_x", "Size X", 0.001, 1000, 0.001, 1);
			add_spin("size_y", "Size Y", 0.001, 1000, 0.001, 1);
			add_spin("size_z", "Size Z", 0.001, 1000, 0.001, 1);
			add_spin("subdivisions", "Subdivisions", 0, 32, 1, 0);
			break;
		case PRIMITIVE_PLANE:
			primitive_dialog->set_title("Replace with Plane");
			add_spin("size_x", "Size X", 0.001, 1000, 0.001, 2);
			add_spin("size_z", "Size Z", 0.001, 1000, 0.001, 2);
			add_spin("subdivisions", "Subdivisions", 0, 64, 1, 0);
			break;
		case PRIMITIVE_CYLINDER: {
			primitive_dialog->set_title("Replace with Cylinder");
			add_spin("radius", "Radius", 0.001, 1000, 0.001, 0.5);
			add_spin("height", "Height", 0.001, 1000, 0.001, 1);
			add_spin("segments", "Segments", 3, 128, 1, 16);
			Label *label = memnew(Label);
			label->set_text("Caps");
			primitive_grid->add_child(label);
			CheckBox *caps = memnew(CheckBox);
			caps->set_pressed(true);
			primitive_grid->add_child(caps);
			primitive_fields["caps"] = caps;
			break;
		}
		case PRIMITIVE_SPHERE:
			primitive_dialog->set_title("Replace with UV Sphere");
			add_spin("radius", "Radius", 0.001, 1000, 0.001, 0.5);
			add_spin("rings", "Rings", 2, 64, 1, 8);
			add_spin("segments", "Segments", 3, 128, 1, 16);
			break;
		case PRIMITIVE_RAMP:
			primitive_dialog->set_title("Replace with Ramp");
			add_spin("size_x", "Width", 0.001, 1000, 0.001, 2);
			add_spin("size_y", "Height", 0.001, 1000, 0.001, 1);
			add_spin("size_z", "Length", 0.001, 1000, 0.001, 3);
			break;
		case PRIMITIVE_STAIRS:
			primitive_dialog->set_title("Replace with Stairs");
			add_spin("size_x", "Width", 0.001, 1000, 0.001, 1.5);
			add_spin("size_y", "Height", 0.001, 1000, 0.001, 2);
			add_spin("size_z", "Length", 0.001, 1000, 0.001, 3);
			add_spin("steps", "Steps", 1, 128, 1, 10);
			break;
		case PRIMITIVE_ARCH:
		case PRIMITIVE_DOOR_FRAME:
			primitive_dialog->set_title(primitive_pending == PRIMITIVE_ARCH ? "Replace with Arch" : "Replace with Door Frame");
			add_spin("size_x", "Width", 0.001, 1000, 0.001, primitive_pending == PRIMITIVE_ARCH ? 3 : 2);
			add_spin("size_y", "Height", 0.001, 1000, 0.001, primitive_pending == PRIMITIVE_ARCH ? 3 : 2.5);
			add_spin("size_z", "Depth", 0.001, 1000, 0.001, primitive_pending == PRIMITIVE_ARCH ? 0.5 : 0.2);
			add_spin("opening_x", "Opening Width", 0.001, 1000, 0.001, primitive_pending == PRIMITIVE_ARCH ? 2 : 1);
			add_spin("opening_y", "Opening Height", 0.001, 1000, 0.001, primitive_pending == PRIMITIVE_ARCH ? 2.5 : 2.1);
			if (primitive_pending == PRIMITIVE_ARCH) {
				add_spin("segments", "Segments", 2, 128, 1, 12);
			}
			break;
	}
	primitive_dialog->reset_size();
	primitive_dialog->popup_centered();
}

void EditableMeshEditorPlugin::_on_primitive_confirmed() {
	EditableMesh *mesh = get_edited();
	if (!mesh) {
		return;
	}
	if (modal.is_active()) {
		modal_cancel();
	}

	Ref<EditableMeshData> target = data;
	const bool created = target.is_null();
	if (created) {
		target.instantiate();
	}
	const Dictionary before = target->get_snapshot();
	const Vector3 size(field_value("size_x"), field_value("size_y"), field_value("size_z"));

	switch (primitive_pending) {
		case PRIMITIVE_CUBE:
			target->set_poly(em::primitives::cube(size, int(field_value("subdivisions"))));
			break;
		case PRIMITIVE_PLANE:
			target->set_poly(em::primitives::plane(Vector3(field_value("size_x"), 0, field_value("size_z")), int(field_value("subdivisions"))));
			break;
		case PRIMITIVE_CYLINDER:
			target->set_poly(em::primitives::cylinder(field_value("radius"), field_value("height"), int(field_value("segments")), field_value("caps") > 0.5));
			break;
		case PRIMITIVE_SPHERE:
			target->set_poly(em::primitives::uv_sphere(field_value("radius"), int(field_value("rings")), int(field_value("segments"))));
			break;
		case PRIMITIVE_RAMP:
			target->set_poly(em::primitives::ramp(size));
			break;
		case PRIMITIVE_STAIRS:
			target->set_poly(em::primitives::stairs(size, int(field_value("steps"))));
			break;
		case PRIMITIVE_ARCH:
			target->set_poly(em::primitives::arch(size, field_value("opening_x"), field_value("opening_y"), int(field_value("segments"))));
			break;
		case PRIMITIVE_DOOR_FRAME:
			target->set_poly(em::primitives::door_frame(size, field_value("opening_x"), field_value("opening_y")));
			break;
	}
	selection.clear();

	EditorUndoRedoManager *undo = get_undo_redo();
	undo->create_action("Replace EditableMesh with Primitive", UndoRedo::MERGE_DISABLE, mesh);
	if (created) {
		undo->add_do_method(mesh, "set_mesh_data", target);
		undo->add_undo_method(mesh, "set_mesh_data", Ref<EditableMeshData>());
		undo->commit_action(true);
		bind_data();
	} else {
		add_data_change(target, before, target->get_snapshot());
		undo->commit_action(false);
	}
	refresh_overlay();
}
