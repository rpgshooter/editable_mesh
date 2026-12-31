#include "editable_mesh_editor_plugin.h"

#include <godot_cpp/classes/label.hpp>

using em::editor::SelectMode;

void EditableMeshEditorPlugin::build_texture_dialog() {
	texture_dialog = memnew(ConfirmationDialog);
	texture_dialog->set_title("Texture Position");
	GridContainer *grid = memnew(GridContainer);
	grid->set_columns(2);
	texture_dialog->add_child(grid);

	struct Field {
		const char *label;
		const char *suffix;
		double step;
	};
	const Field fields[TEXTURE_FIELD_COUNT] = {
		{ "Offset X", "m", 0.01 },
		{ "Offset Y", "m", 0.01 },
		{ "Rotation", "deg", 1 },
		{ "Scale X", "", 0.01 },
		{ "Scale Y", "", 0.01 },
	};
	for (int field = 0; field < TEXTURE_FIELD_COUNT; field++) {
		Label *label = memnew(Label);
		label->set_text(fields[field].label);
		grid->add_child(label);
		SpinBox *spin = memnew(SpinBox);
		spin->set_min(-10000);
		spin->set_max(10000);
		spin->set_step(fields[field].step);
		spin->set_suffix(fields[field].suffix);
		spin->set_h_size_flags(Control::SIZE_EXPAND_FILL);
		spin->connect("value_changed", callable_mp(this, &EditableMeshEditorPlugin::_on_texture_changed).bind(field));
		grid->add_child(spin);
		texture_spins[field] = spin;
	}
	texture_dialog->add_button("Fit", false, "fit");
	texture_dialog->add_button("Reset", false, "reset");
	texture_dialog->connect("custom_action", callable_mp(this, &EditableMeshEditorPlugin::_on_texture_action));
	texture_dialog->connect("confirmed", callable_mp(this, &EditableMeshEditorPlugin::_on_texture_confirmed));
	texture_dialog->connect("canceled", callable_mp(this, &EditableMeshEditorPlugin::_on_texture_canceled));
	base_control->add_child(texture_dialog);
}

void EditableMeshEditorPlugin::open_texture_dialog() {
	if (data.is_null()) {
		show_status("This EditableMesh has no mesh data. Use Primitive to create one.");
		return;
	}
	const em::PolyMesh &poly = data->get_poly();
	texture_faces.clear();
	if (mode == SelectMode::OBJECT) {
		for (int f = 0; f < int(poly.faces.size()); f++) {
			texture_faces.push_back(f);
		}
	} else {
		texture_faces = selection.selected_faces(mode, poly);
	}
	if (texture_faces.empty()) {
		show_status("Select faces to place the texture on.");
		return;
	}
	texture_data = data;
	texture_before = data->get_snapshot();
	sync_texture_spins();
	texture_dialog->reset_size();
	texture_dialog->popup_centered();
}

void EditableMeshEditorPlugin::sync_texture_spins() {
	const em::FaceTexture texture = texture_data->get_poly().faces[texture_faces[0]].texture;
	texture_spins[TEXTURE_OFFSET_X]->set_value_no_signal(texture.offset.x);
	texture_spins[TEXTURE_OFFSET_Y]->set_value_no_signal(texture.offset.y);
	texture_spins[TEXTURE_ROTATION]->set_value_no_signal(texture.rotation);
	texture_spins[TEXTURE_SCALE_X]->set_value_no_signal(texture.scale.x);
	texture_spins[TEXTURE_SCALE_Y]->set_value_no_signal(texture.scale.y);
}

void EditableMeshEditorPlugin::_on_texture_changed(double p_value, int p_field) {
	if (texture_data.is_null()) {
		return;
	}
	em::PolyMesh &poly = texture_data->edit_poly();
	for (int f : texture_faces) {
		em::FaceTexture &texture = poly.faces[f].texture;
		switch (p_field) {
			case TEXTURE_OFFSET_X:
				texture.offset.x = p_value;
				break;
			case TEXTURE_OFFSET_Y:
				texture.offset.y = p_value;
				break;
			case TEXTURE_ROTATION:
				texture.rotation = p_value;
				break;
			case TEXTURE_SCALE_X:
				texture.scale.x = p_value;
				break;
			default:
				texture.scale.y = p_value;
				break;
		}
	}
	texture_data->notify_changed();
}

void EditableMeshEditorPlugin::_on_texture_action(const StringName &p_action) {
	EditableMesh *mesh = get_edited();
	if (texture_data.is_null() || !mesh) {
		return;
	}
	if (p_action == StringName("fit")) {
		em::ops::fit_face_texture(texture_data->edit_poly(), texture_faces, mesh->get_uv_scale());
	} else {
		em::ops::set_face_texture(texture_data->edit_poly(), texture_faces, em::FaceTexture());
	}
	sync_texture_spins();
	texture_data->notify_changed();
}

void EditableMeshEditorPlugin::_on_texture_confirmed() {
	if (texture_data.is_valid() && texture_data == data) {
		commit_snapshot("Place Texture", texture_before);
	}
	texture_data.unref();
}

void EditableMeshEditorPlugin::_on_texture_canceled() {
	if (texture_data.is_valid()) {
		texture_data->set_snapshot(texture_before);
	}
	texture_data.unref();
}
