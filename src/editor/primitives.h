#pragma once

#include "../poly_mesh.h"

namespace em::primitives {

PolyMesh cube(const Vector3 &p_size, int p_subdivisions);
PolyMesh plane(const Vector3 &p_size, int p_subdivisions);
PolyMesh cylinder(real_t p_radius, real_t p_height, int p_segments, bool p_caps);
PolyMesh uv_sphere(real_t p_radius, int p_rings, int p_segments);
PolyMesh ramp(const Vector3 &p_size);
PolyMesh stairs(const Vector3 &p_size, int p_steps);
PolyMesh arch(const Vector3 &p_size, real_t p_opening_width, real_t p_opening_height, int p_segments);
PolyMesh door_frame(const Vector3 &p_size, real_t p_opening_width, real_t p_opening_height);

} // namespace em::primitives
