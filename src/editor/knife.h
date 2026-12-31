#pragma once

#include "mesh_ops.h"

namespace em::ops {

struct KnifePoint {
	int vert = -1;
	EdgeRef edge = { -1, -1 };
	int face = -1;
	Vector3 position;
};

struct KnifeView {
	Vector3 eye;
	Vector3 direction;
	bool orthogonal = false;
};

class Knife {
	int start = -1;
	int face = -1;
	std::vector<Vector3> inner;
	std::vector<int> added;
	std::vector<EdgeRef> cuts;

	int insert_on_edge(PolyMesh &r_mesh, const EdgeRef &p_edge, const Vector3 &p_position);
	int split(PolyMesh &r_mesh, int p_face, int p_end);
	bool walk(PolyMesh &r_mesh, const KnifePoint &p_target, const KnifeView &p_view);

public:
	bool has_line() const { return start >= 0 || !inner.empty(); }
	const std::vector<EdgeRef> &get_cuts() const { return cuts; }
	Vector3 last_position(const PolyMesh &p_mesh) const { return inner.empty() ? p_mesh.verts[start] : inner.back(); }
	std::vector<Vector3> open_line(const PolyMesh &p_mesh) const;

	bool add_point(PolyMesh &r_mesh, const KnifePoint &p_target, const KnifeView &p_view);
	void end_line();
	std::vector<EdgeRef> finish(PolyMesh &r_mesh);
};

KnifePoint locate_on_surface(const PolyMesh &p_mesh, const Vector3 &p_position, const Vector3 &p_direction);

} // namespace em::ops
