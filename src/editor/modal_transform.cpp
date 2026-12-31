#include "modal_transform.h"

#include "grid_snap.h"

#include <godot_cpp/classes/global_constants.hpp>
#include <godot_cpp/core/math.hpp>

#include <algorithm>
#include <cmath>

namespace em::editor {

namespace {

const real_t VALUE_SNAP = 0.01f;

inline Vector3 camera_forward(const Camera3D *p_camera) {
	return -p_camera->get_camera_transform().basis.get_column(2).normalized();
}

Basis outer(const Vector3 &p_a) {
	return Basis(p_a * p_a.x, p_a * p_a.y, p_a * p_a.z);
}

Transform3D about_pivot(const Vector3 &p_pivot, const Basis &p_basis) {
	return Transform3D(Basis(), p_pivot) * Transform3D(p_basis, Vector3()) * Transform3D(Basis(), -p_pivot);
}

} // namespace

void ModalTransform::begin(Kind p_kind, const Camera3D *p_camera, const Vector2 &p_mouse, const Vector3 &p_pivot, const Basis &p_local_basis) {
	kind = p_kind;
	constraint = FREE;
	axis = Vector3();
	axis_index = -1;
	axis_local = false;
	local_basis = p_local_basis;
	start_mouse = p_mouse;
	pivot = p_pivot;
	anchor = p_pivot;
	snapped_last = false;
	numeric = String();
	value_label = String();
	current = Transform3D();
	current_value = 0.0;
	accumulated_angle = 0.0;

	const Transform3D cam = p_camera->get_camera_transform();
	pivot_depth = std::max<real_t>((pivot - cam.origin).dot(camera_forward(p_camera)), p_camera->get_near() * 2.0f);
	world_per_pixel = p_camera->project_position(p_mouse + Vector2(1, 0), pivot_depth).distance_to(p_camera->project_position(p_mouse, pivot_depth));
	last_rotate_dir = p_mouse - p_camera->unproject_position(pivot);
}

void ModalTransform::set_snap_steps(real_t p_grid, real_t p_angle_degrees, real_t p_scale) {
	grid_step = p_grid;
	angle_step = p_angle_degrees;
	scale_step = p_scale;
}

void ModalTransform::set_custom_axis(const Vector3 &p_axis) {
	if (p_axis.length_squared() < 1e-12) {
		return;
	}
	constraint = AXIS;
	axis = p_axis.normalized();
	axis_index = -1;
	axis_local = false;
}

void ModalTransform::toggle_axis(int p_index, bool p_plane) {
	const Constraint wanted = p_plane ? PLANE : AXIS;
	if (constraint == wanted && axis_index == p_index) {
		if (!axis_local) {
			axis_local = true;
		} else {
			constraint = FREE;
			axis_index = -1;
			axis_local = false;
			axis = Vector3();
			return;
		}
	} else {
		constraint = wanted;
		axis_index = p_index;
		axis_local = false;
	}
	Vector3 global;
	global[p_index] = 1;
	axis = axis_local ? local_basis.get_column(p_index).normalized() : global;
	if (axis.length_squared() < 1e-12) {
		axis = global;
	}
}

bool ModalTransform::handle_numeric_key(int64_t p_keycode, char32_t p_unicode) {
	if (p_keycode == KEY_BACKSPACE) {
		if (!numeric.is_empty()) {
			numeric = numeric.substr(0, numeric.length() - 1);
		}
		return true;
	}
	if ((p_unicode >= '0' && p_unicode <= '9') || p_unicode == '.') {
		numeric += String::chr(p_unicode);
		return true;
	}
	if (p_unicode == '-') {
		numeric = numeric.begins_with("-") ? numeric.substr(1) : "-" + numeric;
		return true;
	}
	return false;
}

bool ModalTransform::numeric_value(real_t &r_value) const {
	if (numeric.is_empty() || !numeric.is_valid_float()) {
		return false;
	}
	r_value = real_t(numeric.to_float());
	return true;
}

Vector3 ModalTransform::closest_on_axis(const Camera3D *p_camera, const Vector2 &p_mouse) const {
	const Vector3 origin = p_camera->project_ray_origin(p_mouse);
	const Vector3 dir = p_camera->project_ray_normal(p_mouse);
	const Vector3 w0 = pivot - origin;
	const real_t b = axis.dot(dir);
	const real_t denom = 1.0f - b * b;
	if (denom < 1e-4f) {
		const Vector3 on_view = p_camera->project_position(p_mouse, pivot_depth);
		return pivot + axis * (on_view - pivot).dot(axis);
	}
	const real_t s = (b * dir.dot(w0) - axis.dot(w0)) / denom;
	return pivot + axis * s;
}

Vector3 ModalTransform::on_plane(const Camera3D *p_camera, const Vector2 &p_mouse) const {
	const Vector3 origin = p_camera->project_ray_origin(p_mouse);
	const Vector3 dir = p_camera->project_ray_normal(p_mouse);
	const real_t denom = dir.dot(axis);
	if (std::abs(denom) < 1e-4f) {
		const Vector3 on_view = p_camera->project_position(p_mouse, pivot_depth);
		return on_view - axis * (on_view - pivot).dot(axis);
	}
	const real_t t = (pivot - origin).dot(axis) / denom;
	return origin + dir * t;
}

void ModalTransform::update(const Camera3D *p_camera, const Vector2 &p_mouse, bool p_snap) {
	real_t typed = 0;
	const bool has_typed = numeric_value(typed);
	snapped_last = p_snap && !has_typed;

	switch (kind) {
		case TRANSLATE: {
			Vector3 delta;
			if (constraint == AXIS) {
				delta = axis * (has_typed ? typed : (closest_on_axis(p_camera, p_mouse) - closest_on_axis(p_camera, start_mouse)).dot(axis));
			} else if (constraint == PLANE) {
				delta = on_plane(p_camera, p_mouse) - on_plane(p_camera, start_mouse);
			} else {
				delta = p_camera->project_position(p_mouse, pivot_depth) - p_camera->project_position(start_mouse, pivot_depth);
			}
			if (snapped_last) {
				const SnapConstraint snap_constraint = constraint == AXIS ? SnapConstraint::AXIS : (constraint == PLANE ? SnapConstraint::PLANE : SnapConstraint::FREE);
				delta = grid_snap_delta(anchor, delta, snap_constraint, axis_local ? -1 : axis_index, axis, grid_step);
			}
			current = Transform3D(Basis(), delta);
			current_value = constraint == AXIS ? delta.dot(axis) : delta.length();
			break;
		}
		case ROTATE: {
			const Vector2 dir = p_mouse - p_camera->unproject_position(pivot);
			if (dir.length_squared() > 1.0f && last_rotate_dir.length_squared() > 1.0f) {
				const real_t cross = last_rotate_dir.x * dir.y - last_rotate_dir.y * dir.x;
				accumulated_angle += std::atan2(cross, last_rotate_dir.dot(dir));
			}
			if (dir.length_squared() > 1.0f) {
				last_rotate_dir = dir;
			}
			const Vector3 forward = camera_forward(p_camera);
			const Vector3 rotation_axis = constraint == FREE ? forward : axis;
			real_t angle = rotation_axis.dot(forward) >= 0 ? accumulated_angle : -accumulated_angle;
			if (has_typed) {
				angle = Math::deg_to_rad(typed);
			} else if (p_snap) {
				angle = Math::deg_to_rad(snap_step(Math::rad_to_deg(angle), angle_step));
			}
			current = about_pivot(pivot, Basis(rotation_axis, angle));
			current_value = Math::rad_to_deg(angle);
			break;
		}
		case SCALE: {
			const Vector2 pivot_screen = p_camera->unproject_position(pivot);
			real_t factor = p_mouse.distance_to(pivot_screen) / std::max<real_t>(start_mouse.distance_to(pivot_screen), 1.0f);
			if (has_typed) {
				factor = typed;
			} else if (p_snap) {
				factor = snap_step(factor, scale_step);
			}
			Basis basis;
			if (constraint == FREE) {
				basis = Basis().scaled(Vector3(factor, factor, factor));
			} else {
				const Basis projector = outer(axis);
				const Basis along = constraint == AXIS ? projector : Basis() - projector;
				basis = Basis() + along * (factor - 1.0f);
			}
			current = about_pivot(pivot, basis);
			current_value = factor;
			break;
		}
		case VALUE: {
			real_t value = std::max<real_t>(0, p_mouse.x - start_mouse.x) * world_per_pixel;
			if (has_typed) {
				value = typed;
			} else if (p_snap) {
				value = snap_step(value, VALUE_SNAP);
			}
			current_value = value;
			break;
		}
		case NONE:
			break;
	}
}

bool ModalTransform::move_anchor_to(const Vector3 &p_target, real_t p_tolerance) {
	real_t typed = 0;
	if (kind != TRANSLATE || numeric_value(typed)) {
		return false;
	}
	Vector3 delta = p_target - anchor;
	if (constraint != FREE) {
		const Vector3 along = axis * delta.dot(axis);
		delta = constraint == AXIS ? along : delta - along;
	}
	if ((anchor + delta).distance_to(p_target) > p_tolerance) {
		return false;
	}
	current = Transform3D(Basis(), delta);
	current_value = constraint == AXIS ? delta.dot(axis) : delta.length();
	return true;
}

String ModalTransform::describe() const {
	static const char *AXIS_NAMES[3] = { "X", "Y", "Z" };
	static const char *PLANE_NAMES[3] = { "YZ", "XZ", "XY" };
	String where;
	if (constraint != FREE) {
		if (axis_index < 0) {
			where = " Along Normal";
		} else {
			where = String(" ") + (constraint == PLANE ? PLANE_NAMES : AXIS_NAMES)[axis_index] + (axis_local ? " (Local)" : "");
		}
	}
	auto amount = [&](int p_decimals) {
		return numeric.is_empty() ? String::num(current_value, p_decimals) : numeric;
	};
	switch (kind) {
		case TRANSLATE:
			return vformat("Move%s: %s m", where, amount(3));
		case ROTATE:
			return vformat("Rotate%s: %s", where, amount(1)) + String::utf8("\u00b0");
		case SCALE:
			return vformat("Scale%s: %s", where, amount(3));
		case VALUE:
			return vformat("%s: %s", value_label, amount(3));
		default:
			return String();
	}
}

} // namespace em::editor
