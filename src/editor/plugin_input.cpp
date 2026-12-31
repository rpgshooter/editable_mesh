#include "editable_mesh_editor_plugin.h"
#include "plugin_constants.h"

#include <godot_cpp/classes/editor_interface.hpp>
#include <godot_cpp/classes/editor_settings.hpp>
#include <godot_cpp/classes/input.hpp>
#include <godot_cpp/classes/input_event_key.hpp>
#include <godot_cpp/classes/input_event_mouse_button.hpp>
#include <godot_cpp/classes/input_event_mouse_motion.hpp>

#include <algorithm>

using em::editor::ModalTransform;
using em::editor::SelectMode;
using em::editor::VERTEX_PICK_RADIUS;
using em::editor::EDGE_PICK_RADIUS;

namespace {

const real_t DRAG_THRESHOLD = 4.0f;

} // namespace

int32_t EditableMeshEditorPlugin::_forward_3d_gui_input(Camera3D *p_camera, const Ref<InputEvent> &p_event) {
	EditableMesh *mesh = get_edited();
	if (!mesh || !mesh->is_inside_tree()) {
		return AFTER_GUI_INPUT_PASS;
	}

	const Ref<InputEventMouseMotion> motion = p_event;
	const Ref<InputEventMouseButton> button = p_event;
	const Ref<InputEventKey> key = p_event;
	if (motion.is_valid()) {
		last_mouse = motion->get_position();
	} else if (button.is_valid()) {
		last_mouse = button->get_position();
	}

	if (modal.is_active()) {
		if (modal_op == ModalOp::KNIFE && motion.is_valid() && motion->get_button_mask().has_flag(MOUSE_BUTTON_MASK_MIDDLE)) {
			return AFTER_GUI_INPUT_PASS;
		}
		if (motion.is_valid()) {
			modal_update(p_camera, motion->get_position(), motion->is_ctrl_pressed());
			return consume();
		}
		if (button.is_valid() && button->is_pressed()) {
			if (modal_op == ModalOp::KNIFE) {
				if (button->get_button_index() == MOUSE_BUTTON_LEFT) {
					add_knife_point(p_camera, button->get_position(), button->is_ctrl_pressed());
					return consume();
				}
				if (button->get_button_index() == MOUSE_BUTTON_RIGHT) {
					if (knife.has_line()) {
						end_knife_line(p_camera, button->get_position(), button->is_ctrl_pressed());
					} else {
						modal_cancel();
					}
					return consume();
				}
				return AFTER_GUI_INPUT_PASS;
			}
			const bool loop_cut = modal_op == ModalOp::LOOP_CUT;
			if (button->get_button_index() == MOUSE_BUTTON_LEFT) {
				if (loop_cut && loop_cut_picking) {
					start_loop_cut_slide(p_camera, button->get_position(), button->is_ctrl_pressed());
				} else {
					modal_confirm();
				}
				return consume();
			}
			if (button->get_button_index() == MOUSE_BUTTON_RIGHT) {
				if (loop_cut && !loop_cut_picking) {
					confirm_centered_loop_cut();
				} else {
					modal_cancel();
				}
				return consume();
			}
			const bool wheel_up = button->get_button_index() == MOUSE_BUTTON_WHEEL_UP;
			if (modal_steps() && (wheel_up || button->get_button_index() == MOUSE_BUTTON_WHEEL_DOWN)) {
				*modal_steps() = std::clamp(*modal_steps() + (wheel_up ? 1 : -1), 1, 32);
				modal_update(p_camera, last_mouse, button->is_ctrl_pressed());
				return consume();
			}
			return AFTER_GUI_INPUT_PASS;
		}
		if (key.is_valid() && (key->get_keycode() == KEY_CTRL || key->get_keycode() == KEY_META)) {
			modal_update(p_camera, last_mouse, key->is_pressed());
			return consume();
		}
		if (key.is_valid() && key->is_pressed()) {
			const Key code = key->get_keycode();
			if (code == KEY_ESCAPE) {
				modal_cancel();
			} else if (code == KEY_ENTER || code == KEY_KP_ENTER || code == KEY_SPACE) {
				if (!(modal_op == ModalOp::LOOP_CUT && loop_cut_picking)) {
					modal_confirm();
				}
			} else if ((code == KEY_X || code == KEY_Y || code == KEY_Z) && modal.get_kind() != ModalTransform::VALUE) {
				modal.toggle_axis(code == KEY_X ? 0 : (code == KEY_Y ? 1 : 2), key->is_shift_pressed());
				modal_update(p_camera, last_mouse, key->is_ctrl_pressed());
			} else if ((code == KEY_PAGEUP || code == KEY_PAGEDOWN) && modal_steps()) {
				*modal_steps() = std::clamp(*modal_steps() + (code == KEY_PAGEUP ? 1 : -1), 1, 32);
				modal_update(p_camera, last_mouse, key->is_ctrl_pressed());
			} else if (code == KEY_I && modal_op == ModalOp::INSET) {
				inset_individual = !inset_individual;
				modal_update(p_camera, last_mouse, key->is_ctrl_pressed());
			} else if (modal.handle_numeric_key(code, char32_t(key->get_unicode()))) {
				modal_update(p_camera, last_mouse, key->is_ctrl_pressed());
			}
			return consume();
		}
		return consume();
	}

	if (key.is_valid()) {
		if (Input::get_singleton()->is_mouse_button_pressed(MOUSE_BUTTON_RIGHT)) {
			return AFTER_GUI_INPUT_PASS;
		}
		const bool execute = key->is_pressed() && !key->is_echo();
		return handle_shortcut(key, p_camera, execute) ? consume() : AFTER_GUI_INPUT_PASS;
	}

	if (mode == SelectMode::OBJECT) {
		return AFTER_GUI_INPUT_PASS;
	}

	if (motion.is_valid()) {
		if (pending_key != 0) {
			const int pending = pending_key;
			pending_key = 0;
			update_hover(p_camera, motion->get_position());
			start_operation(pending, p_camera, motion->get_position());
			return consume();
		}
		if (lmb_down) {
			drag_pos = motion->get_position();
			if (!box_active && drag_pos.distance_to(press_pos) > DRAG_THRESHOLD) {
				box_active = true;
			}
			if (box_active) {
				update_overlays();
			}
			return consume();
		}
		update_hover(p_camera, motion->get_position());
		return AFTER_GUI_INPUT_PASS;
	}

	if (button.is_valid() && button->get_button_index() == MOUSE_BUTTON_LEFT) {
		if (button->is_pressed()) {
			if (button->is_alt_pressed()) {
				// Alt+LMB orbits with 3-button mouse emulation.
				const bool emulate = EditorInterface::get_singleton()->get_editor_settings()->get_setting("editors/3d/navigation/emulate_3_button_mouse");
				if (emulate) {
					return AFTER_GUI_INPUT_PASS;
				}
				lmb_down = false;
				loop_select(p_camera, button->get_position(), button->is_ctrl_pressed(), button->is_shift_pressed());
				return consume();
			}
			if (button->is_double_click()) {
				lmb_down = false;
				loop_select(p_camera, button->get_position(), button->is_ctrl_pressed(), button->is_shift_pressed());
				return consume();
			}
			lmb_down = true;
			box_active = false;
			press_pos = button->get_position();
			drag_pos = press_pos;
			return consume();
		}
		if (!lmb_down) {
			return AFTER_GUI_INPUT_PASS;
		}
		lmb_down = false;
		if (box_active) {
			box_active = false;
			ensure_picker();
			const bool subtract = button->is_ctrl_pressed();
			if (!button->is_shift_pressed() && !subtract) {
				selection.clear();
			}
			const Rect2 rect = Rect2(press_pos, Vector2()).expand(drag_pos);
			picker.box_select(p_camera, rect, mode, xray, selection, subtract);
			refresh_overlay();
		} else {
			handle_click(p_camera, button->get_position(), button->is_shift_pressed());
		}
		return consume();
	}

	return AFTER_GUI_INPUT_PASS;
}

int32_t EditableMeshEditorPlugin::consume() {
	get_viewport()->set_input_as_handled();
	return AFTER_GUI_INPUT_STOP;
}

void EditableMeshEditorPlugin::handle_click(Camera3D *p_camera, const Vector2 &p_mouse, bool p_shift) {
	ensure_picker();
	const em::PolyMesh &poly = data->get_poly();
	(void)poly;
	switch (mode) {
		case SelectMode::VERTEX: {
			const int v = picker.pick_vertex(p_camera, p_mouse, VERTEX_PICK_RADIUS * EditorInterface::get_singleton()->get_editor_scale(), xray);
			if (!p_shift) {
				selection.verts.clear();
				vert_history.clear();
			}
			if (v >= 0) {
				if (p_shift && selection.verts.count(v)) {
					selection.verts.erase(v);
					track_vertex(v, false);
				} else {
					selection.verts.insert(v);
					track_vertex(v, true);
				}
			}
			break;
		}
		case SelectMode::EDGE: {
			em::ops::EdgeRef edge;
			const bool found = picker.pick_edge(p_camera, p_mouse, EDGE_PICK_RADIUS * EditorInterface::get_singleton()->get_editor_scale(), xray, edge);
			if (!p_shift) {
				selection.edges.clear();
			}
			if (found) {
				const uint64_t key = em::edge_key(edge.a, edge.b);
				if (p_shift && selection.edges.count(key)) {
					selection.edges.erase(key);
				} else {
					selection.edges.insert(key);
				}
			}
			break;
		}
		case SelectMode::FACE: {
			const int f = picker.pick_face(p_camera, p_mouse);
			if (!p_shift) {
				selection.faces.clear();
			}
			if (f >= 0) {
				if (p_shift && selection.faces.count(f)) {
					selection.faces.erase(f);
				} else {
					selection.faces.insert(f);
				}
			}
			break;
		}
		default:
			break;
	}
	refresh_overlay();
}

void EditableMeshEditorPlugin::update_hover(Camera3D *p_camera, const Vector2 &p_mouse) {
	if (data.is_null()) {
		return;
	}
	ensure_picker();
	em::editor::Hover next;
	const real_t scale = EditorInterface::get_singleton()->get_editor_scale();
	switch (mode) {
		case SelectMode::VERTEX:
			next.vert = picker.pick_vertex(p_camera, p_mouse, VERTEX_PICK_RADIUS * scale, xray);
			break;
		case SelectMode::EDGE: {
			em::ops::EdgeRef edge;
			if (picker.pick_edge(p_camera, p_mouse, EDGE_PICK_RADIUS * scale, xray, edge)) {
				next.edge = edge;
			}
			break;
		}
		case SelectMode::FACE:
			next.face = picker.pick_face(p_camera, p_mouse);
			break;
		default:
			break;
	}
	if (next != hover) {
		hover = next;
		refresh_highlight();
	}
}
