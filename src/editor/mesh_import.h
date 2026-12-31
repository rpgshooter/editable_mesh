#pragma once

#include "../poly_mesh.h"

#include <godot_cpp/classes/mesh.hpp>

namespace em {

PolyMesh from_mesh(const godot::Ref<godot::Mesh> &p_mesh);

} // namespace em
