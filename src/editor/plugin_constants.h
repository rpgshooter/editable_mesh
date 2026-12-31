#pragma once

#include <godot_cpp/core/math_defs.hpp>

namespace em::editor {

inline constexpr real_t VERTEX_PICK_RADIUS = 10.0f;
inline constexpr real_t EDGE_PICK_RADIUS = 7.0f;

inline constexpr real_t AUTO_MERGE_DISTANCE = 0.001f;

inline constexpr int OP_LOOP_CUT = -1;
inline constexpr int MESH_DUPLICATE_OP = -2;
inline constexpr int OP_KNIFE = -3;

} // namespace em::editor
