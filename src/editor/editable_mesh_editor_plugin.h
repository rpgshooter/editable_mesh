#pragma once

#include "../editable_mesh.h"
#include "knife.h"
#include "modal_transform.h"
#include "overlay.h"
#include "selection.h"

#include <godot_cpp/classes/accept_dialog.hpp>
#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/check_box.hpp>
#include <godot_cpp/classes/confirmation_dialog.hpp>
#include <godot_cpp/classes/editor_context_menu_plugin.hpp>
#include <godot_cpp/classes/editor_file_dialog.hpp>
#include <godot_cpp/classes/editor_plugin.hpp>
#include <godot_cpp/classes/grid_container.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/input_event.hpp>
#include <godot_cpp/classes/input_event_key.hpp>
#include <godot_cpp/classes/menu_button.hpp>
#include <godot_cpp/classes/popup_menu.hpp>
#include <godot_cpp/classes/spin_box.hpp>

#include <map>

using namespace godot;

class EditableMeshContextMenu : public EditorContextMenuPlugin {
	GDCLASS(EditableMeshContextMenu, EditorContextMenuPlugin);

	Callable convert;

protected:
	static void _bind_methods() {}

public:
	void set_convert(const Callable &p_convert) { convert = p_convert; }
	void _popup_menu(const PackedStringArray &p_paths) override;
};

class EditableMeshEditorPlugin : public EditorPlugin {
	GDCLASS(EditableMeshEditorPlugin, EditorPlugin);

	using SelectMode = em::editor::SelectMode;
	using ModalTransform = em::editor::ModalTransform;

	enum class ModalOp {
		TRANSFORM,
		EXTRUDE,
		INSET,
		BEVEL,
		LOOP_CUT,
		KNIFE,
		DUPLICATE,
	};

	enum PrimitiveId {
		PRIMITIVE_CUBE,
		PRIMITIVE_PLANE,
		PRIMITIVE_CYLINDER,
		PRIMITIVE_SPHERE,
		PRIMITIVE_RAMP,
		PRIMITIVE_STAIRS,
		PRIMITIVE_ARCH,
		PRIMITIVE_DOOR_FRAME,
	};

	enum BakeId {
		BAKE_TO_NODE,
		BAKE_SAVE_MESH,
		BAKE_TRIMESH_COLLISION,
		BAKE_CONVEX_COLLISION,
	};

	enum DeleteId {
		DELETE_VERTICES,
		DELETE_EDGES,
		DELETE_FACES,
		DELETE_ONLY_FACES,
		DISSOLVE_VERTICES,
		DISSOLVE_EDGES,
		DISSOLVE_FACES,
		LIMITED_DISSOLVE,
	};

	enum MergeId {
		MERGE_CENTER,
		MERGE_FIRST,
		MERGE_LAST,
		MERGE_COLLAPSE,
		MERGE_BY_DISTANCE,
	};

	enum SelectId {
		SELECT_ALL,
		SELECT_NONE,
		SELECT_INVERT,
		SELECT_LINKED,
		SELECT_MORE,
		SELECT_LESS,
		SELECT_BOUNDARY,
		SELECT_NON_MANIFOLD,
	};

	enum MeshId {
		MESH_FILL,
		MESH_BRIDGE,
		MESH_SPLIT,
		MESH_DUPLICATE,
		MESH_FLIP,
		MESH_SHORTCUTS,
	};

	enum MirrorId {
		MIRROR_X,
		MIRROR_Y,
		MIRROR_Z,
		MIRROR_APPLY,
	};

	enum TextureField {
		TEXTURE_OFFSET_X,
		TEXTURE_OFFSET_Y,
		TEXTURE_ROTATION,
		TEXTURE_SCALE_X,
		TEXTURE_SCALE_Y,
		TEXTURE_FIELD_COUNT,
	};

	enum MaterialId {
		MATERIAL_ADD_SLOT = 1,
		MATERIAL_REMOVE_SLOT = 2,
		MATERIAL_TEXTURE_POSITION = 3,
		MATERIAL_ASSIGN_BASE = 1000,
		MATERIAL_SELECT_BASE = 2000,
		MATERIAL_DESELECT_BASE = 3000,
		MATERIAL_PROTOTYPE_BASE = 4000,
	};

	enum ValueDialogKind {
		VALUE_NONE,
		VALUE_LIMITED_DISSOLVE,
		VALUE_MERGE_DISTANCE,
	};

	ObjectID node_id;
	Ref<EditableMeshData> data;
	Transform3D last_global;

	SelectMode mode = SelectMode::OBJECT;
	SelectMode last_element_mode = SelectMode::FACE;
	em::editor::Selection selection;
	em::editor::Hover hover;
	em::editor::Picker picker;
	bool picker_dirty = true;
	em::editor::Overlay overlay;
	bool xray = false;

	bool lmb_down = false;
	bool box_active = false;
	Vector2 press_pos;
	Vector2 drag_pos;

	ModalTransform modal;
	ModalOp modal_op = ModalOp::TRANSFORM;
	Dictionary modal_before;
	em::editor::Selection modal_selection_before;
	em::PolyMesh modal_base;
	std::vector<int> modal_verts;
	std::vector<Vector3> modal_original;
	std::vector<int> modal_faces;
	std::vector<em::ops::EdgeRef> modal_edges;
	bool inset_individual = false;
	int bevel_segments = 1;
	int loop_cuts = 1;
	em::ops::EdgeRef loop_cut_edge;
	bool loop_cut_picking = false;
	bool loop_cut_has_ring = false;
	uint64_t preview_key = 0;
	int preview_cuts = 0;
	em::ops::Knife knife;
	em::ops::KnifePoint knife_point;
	em::editor::Picker merge_picker;
	std::vector<char> merge_ignored;
	Vector2 modal_start_mouse;
	Vector2 last_mouse;
	int pending_key = 0;
	std::vector<int> vert_history;

	HBoxContainer *toolbar = nullptr;
	Control *base_control = nullptr;
	Button *convert_button = nullptr;
	Ref<EditableMeshContextMenu> context_menu;
	String size_text;
	Button *mode_buttons[4] = {};
	Button *xray_button = nullptr;
	MenuButton *primitive_menu = nullptr;
	MenuButton *bake_menu = nullptr;
	MenuButton *select_menu = nullptr;
	MenuButton *mesh_menu = nullptr;
	MenuButton *material_menu = nullptr;
	PopupMenu *prototype_submenu = nullptr;
	PopupMenu *delete_menu = nullptr;
	PopupMenu *merge_menu = nullptr;
	PopupMenu *merge_submenu = nullptr;
	PopupMenu *mirror_submenu = nullptr;
	AcceptDialog *shortcuts_dialog = nullptr;
	ConfirmationDialog *texture_dialog = nullptr;
	SpinBox *texture_spins[TEXTURE_FIELD_COUNT] = {};
	Ref<EditableMeshData> texture_data;
	Dictionary texture_before;
	std::vector<int> texture_faces;
	ConfirmationDialog *value_dialog = nullptr;
	SpinBox *value_spin = nullptr;
	ValueDialogKind value_kind = VALUE_NONE;
	real_t dissolve_angle = 5.0;
	real_t merge_distance = 0.001;
	ConfirmationDialog *primitive_dialog = nullptr;
	GridContainer *primitive_grid = nullptr;
	std::map<String, Control *> primitive_fields;
	PrimitiveId primitive_pending = PRIMITIVE_CUBE;
	EditorFileDialog *save_dialog = nullptr;
	Button *snap_button = nullptr;
	Button *auto_merge_button = nullptr;
	ConfirmationDialog *snap_dialog = nullptr;
	SpinBox *snap_grid_spin = nullptr;
	SpinBox *snap_angle_spin = nullptr;
	SpinBox *snap_scale_spin = nullptr;

	bool snap_enabled = false;
	bool auto_merge = false;
	real_t snap_grid = 0.1;
	real_t snap_angle = 15.0;
	real_t snap_scale = 0.1;

	EditableMesh *get_edited() const;
	void bind_data();
	void unbind_data();
	void release();

	void build_ui();
	void build_shortcuts_dialog();
	String modal_text() const;
	void free_ui();
	void sync_mode_buttons();

	void set_mode(SelectMode p_mode);
	void refresh_overlay();
	void refresh_highlight();
	void ensure_picker();
	void show_status(const String &p_message, bool p_failed = false);
	void commit_snapshot(const String &p_name, const Dictionary &p_before);
	void add_data_change(const Ref<EditableMeshData> &p_data, const Dictionary &p_before, const Dictionary &p_after);

	bool handle_shortcut(const Ref<InputEventKey> &p_key, Camera3D *p_camera, bool p_execute);
	int32_t consume();
	void start_operation(int p_key, Camera3D *p_camera, const Vector2 &p_mouse);
	void begin_transform(ModalTransform::Kind p_kind, Camera3D *p_camera, const Vector2 &p_mouse);
	void begin_extrude(Camera3D *p_camera, const Vector2 &p_mouse);
	void begin_inset(Camera3D *p_camera, const Vector2 &p_mouse);
	void begin_bevel(Camera3D *p_camera, const Vector2 &p_mouse);
	void begin_loop_cut(Camera3D *p_camera, const Vector2 &p_mouse);
	void refresh_loop_cut_preview(Camera3D *p_camera, const Vector2 &p_mouse);
	void start_loop_cut_slide(Camera3D *p_camera, const Vector2 &p_mouse, bool p_ctrl);
	void confirm_centered_loop_cut();
	void begin_knife(Camera3D *p_camera, const Vector2 &p_mouse);
	em::ops::KnifePoint pick_knife_point(Camera3D *p_camera, const Vector2 &p_mouse, bool p_middle);
	void refresh_knife_preview(Camera3D *p_camera, const Vector2 &p_mouse, bool p_middle);
	void add_knife_point(Camera3D *p_camera, const Vector2 &p_mouse, bool p_ctrl);
	void end_knife_line(Camera3D *p_camera, const Vector2 &p_mouse, bool p_ctrl);
	bool finish_knife();
	void begin_auto_merge();
	void snap_to_vertex(Camera3D *p_camera);
	int finish_auto_merge();
	real_t loop_cut_slide(Camera3D *p_camera, const Vector2 &p_mouse, bool p_snap) const;
	bool begin_modal_common(const std::vector<int> &p_verts, ModalTransform::Kind p_kind, Camera3D *p_camera, const Vector2 &p_mouse);
	void modal_update(Camera3D *p_camera, const Vector2 &p_mouse, bool p_ctrl);
	int *modal_steps();
	void refresh_value_label();
	void modal_confirm();
	void modal_cancel();

	void delete_selection();
	void delete_with(int p_id);
	void merge_with(int p_id);
	void fill_selection(Camera3D *p_camera);
	void bridge_selection();
	void split_selection();
	void begin_duplicate(Camera3D *p_camera, const Vector2 &p_mouse);
	void flip_selection();
	void toggle_select_all();
	void select_action(int p_id);
	void loop_select(Camera3D *p_camera, const Vector2 &p_mouse, bool p_ring, bool p_extend);
	void select_linked_under_cursor(Camera3D *p_camera, const Vector2 &p_mouse, bool p_extend);
	std::vector<int> ordered_selected_verts() const;
	void track_vertex(int p_vert, bool p_selected);
	void popup_at_mouse(PopupMenu *p_menu);
	void open_value_dialog(ValueDialogKind p_kind);
	void bake_collision(bool p_trimesh);
	void convert_selected_nodes();
	void update_size_text();

	void handle_click(Camera3D *p_camera, const Vector2 &p_mouse, bool p_shift);
	void update_hover(Camera3D *p_camera, const Vector2 &p_mouse);

	void _on_data_changed();
	void _on_node_selection_changed();
	void _on_context_convert(const Array &p_nodes);
	void _on_mode_pressed(int p_mode);
	void _on_xray_toggled(bool p_pressed);
	void _on_snap_toggled(bool p_pressed);
	void _on_auto_merge_toggled(bool p_pressed);
	void _on_snap_settings_pressed();
	void _on_snap_settings_confirmed();
	void load_snap_settings();
	void save_snap_settings();
	void _on_toolbar_op(int p_key);
	void _on_delete_button();
	void _on_delete_menu(int p_id);
	void _on_merge_menu(int p_id);
	void _on_select_menu(int p_id);
	void _on_mesh_menu(int p_id);
	void _on_material_menu(int p_id);
	void _on_material_about_to_popup();
	void build_prototype_submenu();
	void apply_prototype_material(int p_index);
	void _on_value_dialog_confirmed();
	void build_texture_dialog();
	void open_texture_dialog();
	void sync_texture_spins();
	void _on_texture_changed(double p_value, int p_field);
	void _on_texture_action(const StringName &p_action);
	void _on_texture_confirmed();
	void _on_texture_canceled();
	void _on_mirror_about_to_popup();
	void _on_mirror_menu(int p_id);
	void _on_primitive_menu(int p_id);
	void _on_primitive_confirmed();
	void _on_bake_menu(int p_id);
	void _on_save_file_selected(const String &p_path);

	SpinBox *add_spin(const String &p_key, const String &p_label, double p_min, double p_max, double p_step, double p_value);
	double field_value(const String &p_key) const;

protected:
	static void _bind_methods();
	void _notification(int p_what);

public:
	String _get_plugin_name() const override;
	bool _handles(Object *p_object) const override;
	void _edit(Object *p_object) override;
	void _make_visible(bool p_visible) override;
	int32_t _forward_3d_gui_input(Camera3D *p_camera, const Ref<InputEvent> &p_event) override;
	void _forward_3d_draw_over_viewport(Control *p_overlay) override;
	void _process(double p_delta) override;
};
