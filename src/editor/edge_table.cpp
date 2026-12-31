#include "edge_table.h"

#include <algorithm>

namespace em {

namespace {

inline size_t hash_key(uint64_t p_key) {
	p_key ^= p_key >> 32;
	p_key *= 0x9e3779b97f4a7c15ull;
	return size_t(p_key ^ (p_key >> 29));
}

} // namespace

bool EdgeTable::matches(const PolyMesh &p_mesh) const {
	if (face_starts.size() != p_mesh.faces.size() + 1) {
		return false;
	}
	for (size_t face = 0; face < p_mesh.faces.size(); face++) {
		const std::vector<int> &loop = p_mesh.faces[face].verts;
		const int start = face_starts[face];
		if (face_starts[face + 1] - start != int(loop.size()) || !std::equal(loop.begin(), loop.end(), corners.begin() + start)) {
			return false;
		}
	}
	return true;
}

void EdgeTable::update(const PolyMesh &p_mesh) {
	if (matches(p_mesh)) {
		return;
	}
	face_starts.clear();
	corners.clear();
	keys.clear();
	corner_edges.clear();

	face_starts.reserve(p_mesh.faces.size() + 1);
	face_starts.push_back(0);
	for (const Face &face : p_mesh.faces) {
		corners.insert(corners.end(), face.verts.begin(), face.verts.end());
		face_starts.push_back(int(corners.size()));
	}

	size_t slot_count = 16;
	while (slot_count < corners.size() * 2) {
		slot_count *= 2;
	}
	slots.assign(slot_count, -1);
	corner_edges.reserve(corners.size());
	for (const Face &face : p_mesh.faces) {
		const size_t count = face.verts.size();
		for (size_t corner = 0; corner < count; corner++) {
			const uint64_t key = edge_key(face.verts[corner], face.verts[corner + 1 == count ? 0 : corner + 1]);
			size_t slot = hash_key(key) & (slot_count - 1);
			while (slots[slot] >= 0 && keys[slots[slot]] != key) {
				slot = (slot + 1) & (slot_count - 1);
			}
			if (slots[slot] < 0) {
				slots[slot] = int(keys.size());
				keys.push_back(key);
			}
			corner_edges.push_back(slots[slot]);
		}
	}
}

int EdgeTable::find(uint64_t p_key) const {
	if (slots.empty()) {
		return -1;
	}
	size_t slot = hash_key(p_key) & (slots.size() - 1);
	while (slots[slot] >= 0) {
		if (keys[slots[slot]] == p_key) {
			return slots[slot];
		}
		slot = (slot + 1) & (slots.size() - 1);
	}
	return -1;
}

} // namespace em
