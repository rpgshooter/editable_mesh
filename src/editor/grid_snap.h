#pragma once

#include <godot_cpp/variant/vector3.hpp>

#include <cmath>

namespace em::editor {

using godot::real_t;
using godot::Vector3;

enum class SnapConstraint {
	FREE,
	AXIS,
	PLANE,
};

inline real_t snap_step(real_t p_value, real_t p_step) {
	return p_step > 0 ? std::round(p_value / p_step) * p_step : p_value;
}

inline Vector3 grid_snap_delta(const Vector3 &p_anchor, const Vector3 &p_delta, SnapConstraint p_constraint, int p_world_axis, const Vector3 &p_axis, real_t p_grid) {
	if (p_grid <= 0) {
		return p_delta;
	}
	const Vector3 target = p_anchor + p_delta;
	switch (p_constraint) {
		case SnapConstraint::AXIS:
			if (p_world_axis >= 0) {
				return p_axis * (snap_step(target[p_world_axis], p_grid) - p_anchor[p_world_axis]);
			}
			return p_axis * snap_step(p_delta.dot(p_axis), p_grid);
		case SnapConstraint::PLANE: {
			Vector3 out;
			for (int i = 0; i < 3; i++) {
				if (p_world_axis >= 0) {
					out[i] = i == p_world_axis ? 0 : snap_step(target[i], p_grid) - p_anchor[i];
				} else {
					out[i] = snap_step(p_delta[i], p_grid);
				}
			}
			return p_world_axis >= 0 ? out : out - p_axis * out.dot(p_axis);
		}
		case SnapConstraint::FREE:
			break;
	}
	return Vector3(snap_step(target.x, p_grid), snap_step(target.y, p_grid), snap_step(target.z, p_grid)) - p_anchor;
}

} // namespace em::editor
