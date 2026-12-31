#include "editable_mesh_editor_plugin.h"
#include "plugin_constants.h"

#include <godot_cpp/classes/button_group.hpp>
#include <godot_cpp/classes/editor_interface.hpp>
#include <godot_cpp/classes/editor_selection.hpp>
#include <godot_cpp/classes/editor_settings.hpp>
#include <godot_cpp/classes/font.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/popup_menu.hpp>
#include <godot_cpp/classes/sub_viewport.hpp>
#include <godot_cpp/classes/v_separator.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <iterator>

using em::editor::ModalTransform;
using em::editor::SelectMode;
using em::editor::OP_KNIFE;
using em::editor::OP_LOOP_CUT;
using em::editor::MESH_DUPLICATE_OP;

namespace {

const char *MODE_NAMES[4] = { "Object", "Vertex", "Edge", "Face" };

Key with(KeyModifierMask p_modifier, Key p_key) {
	return Key(int64_t(p_modifier) | int64_t(p_key));
}

struct ShortcutRow {
	const char *action;
	const char *keys;
};

const ShortcutRow SHORTCUTS_LEFT[] = {
	{ "Select", "" },
	{ "Add to Selection", "Shift+Click" },
	{ "Box Select", "Drag" },
	{ "Remove with Box", "Ctrl+Drag" },
	{ "Edge Loop", "Alt+Click" },
	{ "Edge Ring", "Ctrl+Alt+Click" },
	{ "All / None", "A" },
	{ "Invert", "Ctrl+I" },
	{ "Linked", "Ctrl+L" },
	{ "Linked Under Mouse", "L" },
	{ "More / Less", "Ctrl+Plus / Minus" },
	{ "View", "" },
	{ "Vertex / Edge / Face Mode", "1 / 2 / 3" },
	{ "Object Mode", "Tab" },
	{ "X-Ray", "Alt+Z" },
};

const ShortcutRow SHORTCUTS_RIGHT[] = {
	{ "Edit", "" },
	{ "Move / Rotate / Scale", "G / R / S" },
	{ "Extrude", "E" },
	{ "Inset", "I" },
	{ "Bevel", "Ctrl+B" },
	{ "Loop Cut", "Ctrl+R" },
	{ "Knife", "K" },
	{ "Fill", "F" },
	{ "Merge", "M" },
	{ "Split", "Y" },
	{ "Duplicate", "Shift+D" },
	{ "Delete", "X" },
	{ "Dissolve", "Ctrl+X" },
	{ "While Moving", "" },
	{ "Axis (Again for Local)", "X / Y / Z" },
	{ "Plane", "Shift+X / Y / Z" },
	{ "Exact Value", "Type a Number" },
	{ "Invert Snap", "Ctrl" },
	{ "Confirm / Cancel", "Click / Escape" },
};

} // namespace

void EditableMeshEditorPlugin::build_ui() {
	toolbar = memnew(HBoxContainer);

	Ref<ButtonGroup> group;
	group.instantiate();
	const char *tooltips[4] = {
		"Object Mode (Tab)\nMove, rotate and scale the whole node.",
		"Vertex Mode (1)",
		"Edge Mode (2)",
		"Face Mode (3)",
	};
	for (int i = 0; i < 4; i++) {
		Button *b = memnew(Button);
		b->set_text(MODE_NAMES[i]);
		b->set_toggle_mode(true);
		b->set_flat(true);
		b->set_button_group(group);
		b->set_tooltip_text(tooltips[i]);
		b->connect("pressed", callable_mp(this, &EditableMeshEditorPlugin::_on_mode_pressed).bind(i));
		toolbar->add_child(b);
		mode_buttons[i] = b;
	}

	xray_button = memnew(Button);
	xray_button->set_text("X-Ray");
	xray_button->set_toggle_mode(true);
	xray_button->set_flat(true);
	xray_button->set_tooltip_text("X-Ray (Alt+Z)\nSee and select through the mesh.");
	xray_button->connect("toggled", callable_mp(this, &EditableMeshEditorPlugin::_on_xray_toggled));
	toolbar->add_child(xray_button);

	snap_button = memnew(Button);
	snap_button->set_text("Snap");
	snap_button->set_toggle_mode(true);
	snap_button->set_flat(true);
	snap_button->set_tooltip_text("Use Snap\nHold Ctrl while moving, rotating or scaling to invert.");
	snap_button->connect("toggled", callable_mp(this, &EditableMeshEditorPlugin::_on_snap_toggled));
	toolbar->add_child(snap_button);

	Button *snap_settings = memnew(Button);
	snap_settings->set_text("...");
	snap_settings->set_flat(true);
	snap_settings->set_tooltip_text("Snap Steps");
	snap_settings->connect("pressed", callable_mp(this, &EditableMeshEditorPlugin::_on_snap_settings_pressed));
	toolbar->add_child(snap_settings);

	auto_merge_button = memnew(Button);
	auto_merge_button->set_text("Auto Merge");
	auto_merge_button->set_toggle_mode(true);
	auto_merge_button->set_flat(true);
	auto_merge_button->set_tooltip_text("Auto Merge\nMoved vertices snap to other vertices and merge with them.");
	auto_merge_button->connect("toggled", callable_mp(this, &EditableMeshEditorPlugin::_on_auto_merge_toggled));
	toolbar->add_child(auto_merge_button);

	toolbar->add_child(memnew(VSeparator));

	struct OpButton {
		const char *text;
		const char *tooltip;
		int key;
	};
	const OpButton ops[] = {
		{ "Extrude", "Extrude (E)\nExtrude the selected faces or open edges.", KEY_E },
		{ "Inset", "Inset (I)\nInset the selected faces. Press I again to inset each face on its own.", KEY_I },
		{ "Bevel", "Bevel (Ctrl+B)\nBevel the selected edges or vertices. The mouse wheel changes the segments.", KEY_B },
		{ "Loop Cut", "Loop Cut (Ctrl+R)\nClick an edge to cut, then slide. The mouse wheel changes the cuts.", OP_LOOP_CUT },
		{ "Knife", "Knife (K)\nClick points to cut between them. Enter confirms, right click starts a new line.\nHold Ctrl to cut edges in the middle.", OP_KNIFE },
	};
	for (const OpButton &op : ops) {
		Button *b = memnew(Button);
		b->set_text(op.text);
		b->set_flat(true);
		b->set_tooltip_text(op.tooltip);
		b->connect("pressed", callable_mp(this, &EditableMeshEditorPlugin::_on_toolbar_op).bind(op.key));
		toolbar->add_child(b);
	}
	Button *delete_button = memnew(Button);
	delete_button->set_text("Delete");
	delete_button->set_flat(true);
	delete_button->set_tooltip_text("Delete (X)\nDelete or dissolve the selection.");
	delete_button->connect("pressed", callable_mp(this, &EditableMeshEditorPlugin::_on_delete_button));
	toolbar->add_child(delete_button);

	mesh_menu = memnew(MenuButton);
	mesh_menu->set_text("Edit");
	mesh_menu->set_flat(true);
	PopupMenu *mesh_popup = mesh_menu->get_popup();
	mesh_popup->add_item("Fill", MESH_FILL, KEY_F);
	mesh_popup->add_item("Bridge", MESH_BRIDGE);
	merge_submenu = memnew(PopupMenu);
	merge_submenu->set_name("MergeSubmenu");
	merge_submenu->add_item("At Center", MERGE_CENTER);
	merge_submenu->add_item("At First", MERGE_FIRST);
	merge_submenu->add_item("At Last", MERGE_LAST);
	merge_submenu->add_item("Collapse", MERGE_COLLAPSE);
	merge_submenu->add_item("By Distance...", MERGE_BY_DISTANCE);
	merge_submenu->connect("id_pressed", callable_mp(this, &EditableMeshEditorPlugin::_on_merge_menu));
	mesh_popup->add_submenu_node_item("Merge", merge_submenu);
	mesh_popup->add_item("Split", MESH_SPLIT, KEY_Y);
	mesh_popup->add_item("Duplicate", MESH_DUPLICATE, with(KEY_MASK_SHIFT, KEY_D));
	mesh_popup->add_separator();
	mesh_popup->add_item("Flip Normals", MESH_FLIP);
	mirror_submenu = memnew(PopupMenu);
	mirror_submenu->add_check_item("X", MIRROR_X);
	mirror_submenu->add_check_item("Y", MIRROR_Y);
	mirror_submenu->add_check_item("Z", MIRROR_Z);
	mirror_submenu->add_separator();
	mirror_submenu->add_item("Apply", MIRROR_APPLY);
	mirror_submenu->connect("about_to_popup", callable_mp(this, &EditableMeshEditorPlugin::_on_mirror_about_to_popup));
	mirror_submenu->connect("id_pressed", callable_mp(this, &EditableMeshEditorPlugin::_on_mirror_menu));
	mesh_popup->add_submenu_node_item("Mirror", mirror_submenu);
	mesh_popup->add_separator();
	mesh_popup->add_item("Keyboard Shortcuts...", MESH_SHORTCUTS);
	mesh_popup->connect("id_pressed", callable_mp(this, &EditableMeshEditorPlugin::_on_mesh_menu));
	// Display only: handle_shortcut() reacts to the keys.
	mesh_menu->set_disable_shortcuts(true);
	toolbar->add_child(mesh_menu);

	select_menu = memnew(MenuButton);
	select_menu->set_text("Select");
	select_menu->set_flat(true);
	PopupMenu *select_popup = select_menu->get_popup();
	select_popup->add_item("All", SELECT_ALL, KEY_A);
	select_popup->add_item("None", SELECT_NONE, with(KEY_MASK_ALT, KEY_A));
	select_popup->add_item("Invert", SELECT_INVERT, with(KEY_MASK_CMD_OR_CTRL, KEY_I));
	select_popup->add_separator();
	select_popup->add_item("Linked", SELECT_LINKED, with(KEY_MASK_CMD_OR_CTRL, KEY_L));
	select_popup->add_item("More", SELECT_MORE, with(KEY_MASK_CMD_OR_CTRL, KEY_EQUAL));
	select_popup->add_item("Less", SELECT_LESS, with(KEY_MASK_CMD_OR_CTRL, KEY_MINUS));
	select_popup->add_separator();
	select_popup->add_item("Boundary Loop", SELECT_BOUNDARY);
	select_popup->add_item("Non-Manifold Edges", SELECT_NON_MANIFOLD);
	select_popup->connect("id_pressed", callable_mp(this, &EditableMeshEditorPlugin::_on_select_menu));
	select_menu->set_disable_shortcuts(true);
	toolbar->add_child(select_menu);

	material_menu = memnew(MenuButton);
	material_menu->set_text("Material");
	material_menu->set_flat(true);
	material_menu->set_tooltip_text("Prototype grids, and the node's material slots for the selected faces");
	material_menu->get_popup()->connect("about_to_popup", callable_mp(this, &EditableMeshEditorPlugin::_on_material_about_to_popup));
	material_menu->get_popup()->connect("id_pressed", callable_mp(this, &EditableMeshEditorPlugin::_on_material_menu));
	build_prototype_submenu();
	toolbar->add_child(material_menu);

	toolbar->add_child(memnew(VSeparator));

	primitive_menu = memnew(MenuButton);
	primitive_menu->set_text("Primitive");
	primitive_menu->set_flat(true);
	primitive_menu->set_tooltip_text("Replace the mesh with a primitive");
	PopupMenu *primitive_popup = primitive_menu->get_popup();
	primitive_popup->add_item("Cube...", PRIMITIVE_CUBE);
	primitive_popup->add_item("Plane...", PRIMITIVE_PLANE);
	primitive_popup->add_item("Cylinder...", PRIMITIVE_CYLINDER);
	primitive_popup->add_item("UV Sphere...", PRIMITIVE_SPHERE);
	primitive_popup->add_separator();
	primitive_popup->add_item("Ramp...", PRIMITIVE_RAMP);
	primitive_popup->add_item("Stairs...", PRIMITIVE_STAIRS);
	primitive_popup->add_item("Arch...", PRIMITIVE_ARCH);
	primitive_popup->add_item("Door Frame...", PRIMITIVE_DOOR_FRAME);
	primitive_popup->connect("id_pressed", callable_mp(this, &EditableMeshEditorPlugin::_on_primitive_menu));
	toolbar->add_child(primitive_menu);

	bake_menu = memnew(MenuButton);
	bake_menu->set_text("Bake");
	bake_menu->set_flat(true);
	PopupMenu *bake_popup = bake_menu->get_popup();
	bake_popup->add_item("Bake to MeshInstance3D", BAKE_TO_NODE);
	bake_popup->add_item("Save Mesh As...", BAKE_SAVE_MESH);
	bake_popup->add_separator();
	bake_popup->add_item("Bake Trimesh Collision (StaticBody child)", BAKE_TRIMESH_COLLISION);
	bake_popup->add_item("Bake Convex Collision (StaticBody child)", BAKE_CONVEX_COLLISION);
	bake_popup->connect("id_pressed", callable_mp(this, &EditableMeshEditorPlugin::_on_bake_menu));
	toolbar->add_child(bake_menu);

	add_control_to_container(CONTAINER_SPATIAL_EDITOR_MENU, toolbar);
	toolbar->hide();

	convert_button = memnew(Button);
	convert_button->set_text("Convert to EditableMesh");
	convert_button->set_flat(true);
	convert_button->connect("pressed", callable_mp(this, &EditableMeshEditorPlugin::convert_selected_nodes));
	add_control_to_container(CONTAINER_SPATIAL_EDITOR_MENU, convert_button);
	convert_button->hide();
	EditorInterface::get_singleton()->get_selection()->connect("selection_changed", callable_mp(this, &EditableMeshEditorPlugin::_on_node_selection_changed));
	context_menu.instantiate();
	context_menu->set_convert(callable_mp(this, &EditableMeshEditorPlugin::_on_context_convert));
	add_context_menu_plugin(EditorContextMenuPlugin::CONTEXT_SLOT_SCENE_TREE, context_menu);

	Control *base = EditorInterface::get_singleton()->get_base_control();
	base_control = base;

	delete_menu = memnew(PopupMenu);
	delete_menu->add_item("Vertices", DELETE_VERTICES);
	delete_menu->add_item("Edges", DELETE_EDGES);
	delete_menu->add_item("Faces", DELETE_FACES);
	delete_menu->add_item("Only Faces", DELETE_ONLY_FACES);
	delete_menu->add_separator();
	delete_menu->add_item("Dissolve Vertices", DISSOLVE_VERTICES);
	delete_menu->add_item("Dissolve Edges", DISSOLVE_EDGES);
	delete_menu->add_item("Dissolve Faces", DISSOLVE_FACES);
	delete_menu->add_item("Limited Dissolve...", LIMITED_DISSOLVE);
	delete_menu->connect("id_pressed", callable_mp(this, &EditableMeshEditorPlugin::_on_delete_menu));
	base->add_child(delete_menu);

	merge_menu = memnew(PopupMenu);
	merge_menu->add_item("At Center", MERGE_CENTER);
	merge_menu->add_item("At First", MERGE_FIRST);
	merge_menu->add_item("At Last", MERGE_LAST);
	merge_menu->add_item("Collapse", MERGE_COLLAPSE);
	merge_menu->add_item("By Distance...", MERGE_BY_DISTANCE);
	merge_menu->connect("id_pressed", callable_mp(this, &EditableMeshEditorPlugin::_on_merge_menu));
	base->add_child(merge_menu);

	build_shortcuts_dialog();
	build_texture_dialog();

	value_dialog = memnew(ConfirmationDialog);
	GridContainer *value_grid = memnew(GridContainer);
	value_grid->set_columns(2);
	Label *value_label = memnew(Label);
	value_label->set_text("Value");
	value_grid->add_child(value_label);
	value_spin = memnew(SpinBox);
	value_spin->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	value_grid->add_child(value_spin);
	value_dialog->add_child(value_grid);
	value_dialog->connect("confirmed", callable_mp(this, &EditableMeshEditorPlugin::_on_value_dialog_confirmed));
	base->add_child(value_dialog);

	primitive_dialog = memnew(ConfirmationDialog);
	primitive_grid = memnew(GridContainer);
	primitive_grid->set_columns(2);
	primitive_dialog->add_child(primitive_grid);
	primitive_dialog->connect("confirmed", callable_mp(this, &EditableMeshEditorPlugin::_on_primitive_confirmed));
	base->add_child(primitive_dialog);

	snap_dialog = memnew(ConfirmationDialog);
	snap_dialog->set_title("Snap Steps");
	GridContainer *snap_grid_container = memnew(GridContainer);
	snap_grid_container->set_columns(2);
	snap_dialog->add_child(snap_grid_container);
	auto add_step = [&](const String &p_label, double p_min, double p_max, double p_step) {
		Label *label = memnew(Label);
		label->set_text(p_label);
		snap_grid_container->add_child(label);
		SpinBox *spin = memnew(SpinBox);
		spin->set_min(p_min);
		spin->set_max(p_max);
		spin->set_step(p_step);
		spin->set_h_size_flags(Control::SIZE_EXPAND_FILL);
		snap_grid_container->add_child(spin);
		return spin;
	};
	snap_grid_spin = add_step("Grid", 0.001, 100, 0.001);
	snap_angle_spin = add_step("Angle (deg)", 0.1, 180, 0.1);
	snap_scale_spin = add_step("Scale", 0.001, 10, 0.001);
	snap_dialog->connect("confirmed", callable_mp(this, &EditableMeshEditorPlugin::_on_snap_settings_confirmed));
	base->add_child(snap_dialog);
	load_snap_settings();

	save_dialog = memnew(EditorFileDialog);
	save_dialog->set_file_mode(EditorFileDialog::FILE_MODE_SAVE_FILE);
	save_dialog->set_access(EditorFileDialog::ACCESS_RESOURCES);
	save_dialog->add_filter("*.res", "Binary Mesh Resource");
	save_dialog->add_filter("*.tres", "Text Mesh Resource");
	save_dialog->add_filter("*.mesh", "Mesh Resource");
	save_dialog->set_title("Save Baked Mesh");
	save_dialog->connect("file_selected", callable_mp(this, &EditableMeshEditorPlugin::_on_save_file_selected));
	base->add_child(save_dialog);

	sync_mode_buttons();
}

void EditableMeshEditorPlugin::build_shortcuts_dialog() {
	shortcuts_dialog = memnew(AcceptDialog);
	shortcuts_dialog->set_title("EditableMesh Shortcuts");
	HBoxContainer *columns = memnew(HBoxContainer);
	columns->add_theme_constant_override("separation", int(40 * EditorInterface::get_singleton()->get_editor_scale()));
	shortcuts_dialog->add_child(columns);
	auto add_column = [&](const ShortcutRow *p_rows, size_t p_count) {
		GridContainer *grid = memnew(GridContainer);
		grid->set_columns(2);
		grid->add_theme_constant_override("h_separation", int(24 * EditorInterface::get_singleton()->get_editor_scale()));
		for (size_t row = 0; row < p_count; row++) {
			const bool heading = p_rows[row].keys[0] == 0;
			Label *action = memnew(Label);
			action->set_text(p_rows[row].action);
			if (heading) {
				action->set_theme_type_variation("HeaderSmall");
			}
			grid->add_child(action);
			Label *keys = memnew(Label);
			keys->set_text(p_rows[row].keys);
			keys->set_modulate(Color(1, 1, 1, 0.65));
			grid->add_child(keys);
		}
		columns->add_child(grid);
	};
	add_column(SHORTCUTS_LEFT, std::size(SHORTCUTS_LEFT));
	add_column(SHORTCUTS_RIGHT, std::size(SHORTCUTS_RIGHT));
	base_control->add_child(shortcuts_dialog);
}

void EditableMeshEditorPlugin::free_ui() {
	if (convert_button) {
		EditorInterface::get_singleton()->get_selection()->disconnect("selection_changed", callable_mp(this, &EditableMeshEditorPlugin::_on_node_selection_changed));
		remove_context_menu_plugin(context_menu);
		context_menu.unref();
		remove_control_from_container(CONTAINER_SPATIAL_EDITOR_MENU, convert_button);
		convert_button->queue_free();
		convert_button = nullptr;
	}
	if (toolbar) {
		remove_control_from_container(CONTAINER_SPATIAL_EDITOR_MENU, toolbar);
		toolbar->queue_free();
		toolbar = nullptr;
	}
	if (primitive_dialog) {
		primitive_dialog->queue_free();
		primitive_dialog = nullptr;
		primitive_grid = nullptr;
	}
	if (save_dialog) {
		save_dialog->queue_free();
		save_dialog = nullptr;
	}
	if (snap_dialog) {
		snap_dialog->queue_free();
		snap_dialog = nullptr;
	}
	if (delete_menu) {
		delete_menu->queue_free();
		delete_menu = nullptr;
	}
	if (merge_menu) {
		merge_menu->queue_free();
		merge_menu = nullptr;
	}
	if (shortcuts_dialog) {
		shortcuts_dialog->queue_free();
		shortcuts_dialog = nullptr;
	}
	if (texture_dialog) {
		texture_dialog->queue_free();
		texture_dialog = nullptr;
	}
	if (value_dialog) {
		value_dialog->queue_free();
		value_dialog = nullptr;
		value_spin = nullptr;
	}
	merge_submenu = nullptr;
	mirror_submenu = nullptr;
	prototype_submenu = nullptr;
	base_control = nullptr;
	primitive_fields.clear();
}

void EditableMeshEditorPlugin::sync_mode_buttons() {
	for (int i = 0; i < 4; i++) {
		if (mode_buttons[i]) {
			mode_buttons[i]->set_pressed_no_signal(int(mode) == i);
		}
	}
}

void EditableMeshEditorPlugin::_forward_3d_draw_over_viewport(Control *p_overlay) {
	if (!get_edited()) {
		return;
	}
	if (box_active) {
		const Color accent = p_overlay->get_theme_color("accent_color", "Editor");
		const Rect2 rect = Rect2(press_pos, Vector2()).expand(drag_pos);
		p_overlay->draw_rect(rect, Color(accent, 0.12), true);
		p_overlay->draw_rect(rect, Color(accent, 0.9), false, 1.0);
	}

	const Ref<Font> font = p_overlay->get_theme_font("font", "Label");
	if (font.is_null()) {
		return;
	}
	const int font_size = p_overlay->get_theme_font_size("font_size", "Label");
	const real_t scale = EditorInterface::get_singleton()->get_editor_scale();
	Vector2 position(10 * scale, p_overlay->get_size().y - 14 * scale);
	for (const String &line : { size_text, modal_text() }) {
		if (line.is_empty()) {
			continue;
		}
		p_overlay->draw_string_outline(font, position, line, HORIZONTAL_ALIGNMENT_LEFT, -1, font_size, int(4 * scale), Color(0, 0, 0, 0.6));
		p_overlay->draw_string(font, position, line, HORIZONTAL_ALIGNMENT_LEFT, -1, font_size, Color(1, 1, 1));
		position.y -= font->get_height(font_size);
	}
}

String EditableMeshEditorPlugin::modal_text() const {
	if (!modal.is_active()) {
		return String();
	}
	if (modal_op == ModalOp::LOOP_CUT && loop_cut_picking) {
		return vformat("Loop Cut (%d)", loop_cuts);
	}
	if (modal_op == ModalOp::KNIFE) {
		return "Knife";
	}
	if (modal_op == ModalOp::EXTRUDE) {
		return modal.describe().replace("Move", "Extrude");
	}
	return modal.describe();
}

void EditableMeshEditorPlugin::popup_at_mouse(PopupMenu *p_menu) {
	if (!p_menu || !base_control || mode == SelectMode::OBJECT) {
		if (mode == SelectMode::OBJECT) {
			show_status("Switch to Vertex, Edge or Face mode first.");
		}
		return;
	}
	const Vector2 mouse = base_control->get_viewport()->get_mouse_position();
	p_menu->reset_size();
	p_menu->set_position(base_control->get_screen_position() - base_control->get_global_position() + mouse);
	p_menu->popup();
}

void EditableMeshEditorPlugin::open_value_dialog(ValueDialogKind p_kind) {
	if (!value_dialog) {
		return;
	}
	value_kind = p_kind;
	if (p_kind == VALUE_LIMITED_DISSOLVE) {
		value_dialog->set_title("Limited Dissolve");
		value_spin->set_min(0);
		value_spin->set_max(180);
		value_spin->set_step(0.1);
		value_spin->set_suffix("deg");
		value_spin->set_value(dissolve_angle);
	} else {
		value_dialog->set_title("Merge by Distance");
		value_spin->set_min(0);
		value_spin->set_max(1000);
		value_spin->set_step(0.0001);
		value_spin->set_suffix("m");
		value_spin->set_value(merge_distance);
	}
	value_dialog->reset_size();
	value_dialog->popup_centered();
}

void EditableMeshEditorPlugin::_on_value_dialog_confirmed() {
	if (data.is_null() || mode == SelectMode::OBJECT) {
		return;
	}
	const Dictionary before = data->get_snapshot();
	em::PolyMesh &poly = data->edit_poly();
	if (value_kind == VALUE_LIMITED_DISSOLVE) {
		dissolve_angle = value_spin->get_value();
		save_snap_settings();
		const std::vector<int> faces = selection.selected_faces(mode, poly);
		const std::vector<int> result = em::ops::limited_dissolve(poly, faces, dissolve_angle);
		selection.set_faces(mode, poly, result);
		vert_history.clear();
		data->notify_changed();
		commit_snapshot("Limited Dissolve", before);
		show_status(vformat("Limited dissolve: %d faces merged.", int(result.size())));
	} else if (value_kind == VALUE_MERGE_DISTANCE) {
		merge_distance = value_spin->get_value();
		save_snap_settings();
		const std::vector<int> verts = selection.affected_vertices(mode, poly);
		const int removed = em::ops::merge_by_distance(poly, verts, merge_distance);
		selection.clear();
		vert_history.clear();
		data->notify_changed();
		commit_snapshot("Merge by Distance", before);
		show_status(vformat("Merged %d vertices%s.", removed, verts.empty() ? " (whole mesh)" : ""));
	}
	value_kind = VALUE_NONE;
}

void EditableMeshEditorPlugin::_on_delete_button() {
	popup_at_mouse(delete_menu);
}

void EditableMeshEditorPlugin::_on_delete_menu(int p_id) {
	delete_with(p_id);
}

void EditableMeshEditorPlugin::_on_merge_menu(int p_id) {
	merge_with(p_id);
}

void EditableMeshEditorPlugin::_on_select_menu(int p_id) {
	if (mode == SelectMode::OBJECT) {
		show_status("Switch to Vertex, Edge or Face mode first.");
		return;
	}
	select_action(p_id);
}

void EditableMeshEditorPlugin::_on_mesh_menu(int p_id) {
	if (p_id == MESH_SHORTCUTS) {
		shortcuts_dialog->popup_centered();
		return;
	}
	if (mode == SelectMode::OBJECT) {
		show_status("Switch to Vertex, Edge or Face mode first.");
		return;
	}
	switch (p_id) {
		case MESH_FILL: {
			Camera3D *camera = EditorInterface::get_singleton()->get_editor_viewport_3d(0)->get_camera_3d();
			if (camera) {
				fill_selection(camera);
			}
			break;
		}
		case MESH_BRIDGE:
			bridge_selection();
			break;
		case MESH_SPLIT:
			split_selection();
			break;
		case MESH_DUPLICATE:
			_on_toolbar_op(MESH_DUPLICATE_OP);
			break;
		case MESH_FLIP:
			flip_selection();
			break;
		default:
			break;
	}
}

void EditableMeshEditorPlugin::_on_mode_pressed(int p_mode) {
	set_mode(SelectMode(p_mode));
}

void EditableMeshEditorPlugin::_on_xray_toggled(bool p_pressed) {
	xray = p_pressed;
	if (xray_button) {
		xray_button->set_pressed_no_signal(xray);
	}
	overlay.set_xray(xray);
	refresh_overlay();
}

void EditableMeshEditorPlugin::_on_toolbar_op(int p_key) {
	if (mode == SelectMode::OBJECT) {
		show_status("Switch to Vertex, Edge or Face mode first.");
		return;
	}
	pending_key = p_key;
	show_status("Move the mouse into the viewport to start.");
}

void EditableMeshEditorPlugin::load_snap_settings() {
	EditorSettings *settings = EditorInterface::get_singleton()->get_editor_settings().ptr();
	snap_enabled = settings->get_project_metadata("editable_mesh", "snap_enabled", false);
	snap_grid = double(settings->get_project_metadata("editable_mesh", "snap_grid", 0.1));
	snap_angle = double(settings->get_project_metadata("editable_mesh", "snap_angle", 15.0));
	snap_scale = double(settings->get_project_metadata("editable_mesh", "snap_scale", 0.1));
	dissolve_angle = double(settings->get_project_metadata("editable_mesh", "dissolve_angle", 5.0));
	merge_distance = double(settings->get_project_metadata("editable_mesh", "merge_distance", 0.001));
	auto_merge = settings->get_project_metadata("editable_mesh", "auto_merge", false);
	snap_button->set_pressed_no_signal(snap_enabled);
	auto_merge_button->set_pressed_no_signal(auto_merge);
}

void EditableMeshEditorPlugin::save_snap_settings() {
	EditorSettings *settings = EditorInterface::get_singleton()->get_editor_settings().ptr();
	settings->set_project_metadata("editable_mesh", "snap_enabled", snap_enabled);
	settings->set_project_metadata("editable_mesh", "snap_grid", snap_grid);
	settings->set_project_metadata("editable_mesh", "snap_angle", snap_angle);
	settings->set_project_metadata("editable_mesh", "snap_scale", snap_scale);
	settings->set_project_metadata("editable_mesh", "dissolve_angle", dissolve_angle);
	settings->set_project_metadata("editable_mesh", "merge_distance", merge_distance);
	settings->set_project_metadata("editable_mesh", "auto_merge", auto_merge);
}

void EditableMeshEditorPlugin::_on_snap_toggled(bool p_pressed) {
	snap_enabled = p_pressed;
	save_snap_settings();
	if (modal.is_active()) {
		update_overlays();
	}
}

void EditableMeshEditorPlugin::_on_auto_merge_toggled(bool p_pressed) {
	auto_merge = p_pressed;
	save_snap_settings();
}

void EditableMeshEditorPlugin::_on_snap_settings_pressed() {
	snap_grid_spin->set_value(snap_grid);
	snap_angle_spin->set_value(snap_angle);
	snap_scale_spin->set_value(snap_scale);
	snap_dialog->reset_size();
	snap_dialog->popup_centered();
}

void EditableMeshEditorPlugin::_on_snap_settings_confirmed() {
	snap_grid = snap_grid_spin->get_value();
	snap_angle = snap_angle_spin->get_value();
	snap_scale = snap_scale_spin->get_value();
	save_snap_settings();
}
