#pragma once

#include "../poly_mesh.h"

#include <cstdint>
#include <vector>

namespace em {

class EdgeTable {
	std::vector<int> face_starts;
	std::vector<int> corners;
	std::vector<uint64_t> keys;
	std::vector<int> corner_edges;
	std::vector<int> slots;

	bool matches(const PolyMesh &p_mesh) const;

public:
	void update(const PolyMesh &p_mesh);

	int size() const { return int(keys.size()); }
	int first(int p_edge) const { return int(keys[p_edge] >> 32); }
	int second(int p_edge) const { return int(keys[p_edge] & 0xffffffff); }
	int find(uint64_t p_key) const;

	int face_begin(int p_face) const { return face_starts[p_face]; }
	int face_end(int p_face) const { return face_starts[p_face + 1]; }
	int corner_edge(int p_corner) const { return corner_edges[p_corner]; }
};

} // namespace em
