#include "editable_mesh_editor_plugin.h"
#include "plugin_constants.h"

#include <godot_cpp/classes/input_event_key.hpp>

using em::editor::ModalTransform;
using em::editor::SelectMode;
using em::editor::OP_KNIFE;
using em::editor::OP_LOOP_CUT;
using em::editor::MESH_DUPLICATE_OP;

bool EditableMeshEditorPlugin::handle_shortcut(const Ref<InputEventKey> &p_key, Camera3D *p_camera, bool p_execute) {
	const Key code = p_key->get_keycode();
	const bool ctrl = p_key->is_command_or_control_pressed();
	const bool shift = p_key->is_shift_pressed();
	const bool alt = p_key->is_alt_pressed();

	if (!ctrl && !alt && !shift) {
		if (code == KEY_TAB) {
			if (p_execute) {
				set_mode(mode == SelectMode::OBJECT ? last_element_mode : SelectMode::OBJECT);
			}
			return true;
		}
		const Key digit = p_key->get_physical_keycode();
		if (digit == KEY_1 || digit == KEY_2 || digit == KEY_3) {
			if (p_execute) {
				set_mode(digit == KEY_1 ? SelectMode::VERTEX : (digit == KEY_2 ? SelectMode::EDGE : SelectMode::FACE));
			}
			return true;
		}
	}
	if (mode == SelectMode::OBJECT || data.is_null()) {
		return false;
	}

	if (!ctrl && !alt && !shift) {
		switch (code) {
			case KEY_G:
			case KEY_R:
			case KEY_S:
			case KEY_E:
			case KEY_I:
				if (p_execute) {
					start_operation(int(code), p_camera, last_mouse);
				}
				return true;
			case KEY_K:
				if (p_execute) {
					start_operation(OP_KNIFE, p_camera, last_mouse);
				}
				return true;
			case KEY_X:
			case KEY_DELETE:
				if (p_execute) {
					_on_delete_button();
				}
				return true;
			case KEY_A:
				if (p_execute) {
					toggle_select_all();
				}
				return true;
			case KEY_F:
				if (p_execute) {
					fill_selection(p_camera);
				}
				return true;
			case KEY_M:
				if (p_execute) {
					popup_at_mouse(merge_menu);
				}
				return true;
			case KEY_Y:
				if (p_execute) {
					split_selection();
				}
				return true;
			case KEY_L:
				if (p_execute) {
					select_linked_under_cursor(p_camera, last_mouse, false);
				}
				return true;
			default:
				break;
		}
	}
	if (ctrl && !alt && !shift) {
		switch (code) {
			case KEY_R:
				if (p_execute) {
					start_operation(OP_LOOP_CUT, p_camera, last_mouse);
				}
				return true;
			case KEY_B:
				if (p_execute) {
					start_operation(int(KEY_B), p_camera, last_mouse);
				}
				return true;
			case KEY_X:
				if (p_execute) {
					delete_with(mode == SelectMode::VERTEX ? DISSOLVE_VERTICES : (mode == SelectMode::EDGE ? DISSOLVE_EDGES : DISSOLVE_FACES));
				}
				return true;
			case KEY_I:
				if (p_execute) {
					select_action(SELECT_INVERT);
				}
				return true;
			case KEY_L:
				if (p_execute) {
					select_action(SELECT_LINKED);
				}
				return true;
			case KEY_KP_ADD:
			case KEY_EQUAL:
				if (p_execute) {
					select_action(SELECT_MORE);
				}
				return true;
			case KEY_KP_SUBTRACT:
			case KEY_MINUS:
				if (p_execute) {
					select_action(SELECT_LESS);
				}
				return true;
			default:
				break;
		}
	}
	if (shift && !ctrl && !alt) {
		if (code == KEY_D) {
			if (p_execute) {
				begin_duplicate(p_camera, last_mouse);
			}
			return true;
		}
		if (code == KEY_L) {
			if (p_execute) {
				select_linked_under_cursor(p_camera, last_mouse, true);
			}
			return true;
		}
	}
	if (alt && !ctrl && !shift) {
		if (code == KEY_Z) {
			if (p_execute) {
				_on_xray_toggled(!xray);
			}
			return true;
		}
		if (code == KEY_M) {
			if (p_execute) {
				split_selection();
			}
			return true;
		}
		if (code == KEY_A) {
			if (p_execute) {
				select_action(SELECT_NONE);
			}
			return true;
		}
	}
	return false;
}

void EditableMeshEditorPlugin::start_operation(int p_key, Camera3D *p_camera, const Vector2 &p_mouse) {
	switch (p_key) {
		case KEY_G:
			begin_transform(ModalTransform::TRANSLATE, p_camera, p_mouse);
			break;
		case KEY_R:
			begin_transform(ModalTransform::ROTATE, p_camera, p_mouse);
			break;
		case KEY_S:
			begin_transform(ModalTransform::SCALE, p_camera, p_mouse);
			break;
		case KEY_E:
			begin_extrude(p_camera, p_mouse);
			break;
		case KEY_I:
			begin_inset(p_camera, p_mouse);
			break;
		case KEY_B:
			begin_bevel(p_camera, p_mouse);
			break;
		case OP_LOOP_CUT:
			begin_loop_cut(p_camera, p_mouse);
			break;
		case OP_KNIFE:
			begin_knife(p_camera, p_mouse);
			break;
		case MESH_DUPLICATE_OP:
			begin_duplicate(p_camera, p_mouse);
			break;
		default:
			break;
	}
}
