#pragma once

#include "mesh_ops.h"

#include <godot_cpp/variant/packed_int32_array.hpp>

#include <vector>

namespace em {

inline std::vector<int> to_indices(const PackedInt32Array &p_array) {
	std::vector<int> out(p_array.size());
	for (int64_t i = 0; i < p_array.size(); i++) {
		out[i] = p_array[i];
	}
	return out;
}

inline PackedInt32Array from_indices(const std::vector<int> &p_indices) {
	PackedInt32Array out;
	out.resize(int64_t(p_indices.size()));
	for (size_t i = 0; i < p_indices.size(); i++) {
		out.set(int64_t(i), p_indices[i]);
	}
	return out;
}

inline std::vector<ops::EdgeRef> to_edges(const PackedInt32Array &p_pairs) {
	std::vector<ops::EdgeRef> out;
	for (int64_t i = 0; i + 1 < p_pairs.size(); i += 2) {
		out.push_back({ p_pairs[i], p_pairs[i + 1] });
	}
	return out;
}

inline PackedInt32Array from_edges(const std::vector<ops::EdgeRef> &p_edges) {
	PackedInt32Array out;
	out.resize(int64_t(p_edges.size() * 2));
	for (size_t i = 0; i < p_edges.size(); i++) {
		out.set(int64_t(i * 2), p_edges[i].a);
		out.set(int64_t(i * 2 + 1), p_edges[i].b);
	}
	return out;
}

} // namespace em
