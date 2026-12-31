#pragma once

#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/transform3d.hpp>
#include <godot_cpp/variant/vector2.hpp>

using namespace godot;

namespace em::editor {

class ModalTransform {
public:
	enum Kind {
		NONE,
		TRANSLATE,
		ROTATE,
		SCALE,
		VALUE,
	};
	enum Constraint {
		FREE,
		AXIS,
		PLANE,
	};

private:
	Kind kind = NONE;
	Constraint constraint = FREE;
	Vector3 axis;
	int axis_index = -1;
	bool axis_local = false;
	Basis local_basis;

	Vector2 start_mouse;
	Vector3 pivot;
	Vector3 anchor;
	real_t grid_step = 0.1;
	real_t angle_step = 15.0;
	real_t scale_step = 0.1;
	bool snapped_last = false;
	real_t pivot_depth = 1.0;
	real_t world_per_pixel = 0.01;

	real_t accumulated_angle = 0.0;
	Vector2 last_rotate_dir;

	String numeric;
	String value_label;

	Transform3D current;
	real_t current_value = 0.0;

	Vector3 closest_on_axis(const Camera3D *p_camera, const Vector2 &p_mouse) const;
	Vector3 on_plane(const Camera3D *p_camera, const Vector2 &p_mouse) const;

public:
	bool is_active() const { return kind != NONE; }
	Kind get_kind() const { return kind; }

	void begin(Kind p_kind, const Camera3D *p_camera, const Vector2 &p_mouse, const Vector3 &p_pivot, const Basis &p_local_basis);
	void end() { kind = NONE; }

	void set_snap_steps(real_t p_grid, real_t p_angle_degrees, real_t p_scale);
	void set_anchor(const Vector3 &p_anchor) { anchor = p_anchor; }
	Vector3 get_moved_anchor() const { return current.xform(anchor); }
	bool move_anchor_to(const Vector3 &p_target, real_t p_tolerance);
	bool is_snapping() const { return snapped_last; }

	void set_custom_axis(const Vector3 &p_axis);
	void toggle_axis(int p_index, bool p_plane);
	void set_value_label(const String &p_label) { value_label = p_label; }
	void set_display_value(real_t p_value) { current_value = p_value; }

	bool handle_numeric_key(int64_t p_keycode, char32_t p_unicode);
	bool numeric_value(real_t &r_value) const;

	void update(const Camera3D *p_camera, const Vector2 &p_mouse, bool p_snap);

	Transform3D get_transform() const { return current; }
	real_t get_value() const { return current_value; }
	Vector3 get_pivot() const { return pivot; }
	Vector3 get_axis() const { return axis; }
	Constraint get_constraint() const { return constraint; }
	String describe() const;
};

} // namespace em::editor
