#pragma once

#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace em {

using godot::real_t;
using godot::Vector2;
using godot::Vector3;

struct FaceTexture {
	Vector2 offset;
	real_t rotation = 0;
	Vector2 scale = Vector2(1, 1);

	bool operator==(const FaceTexture &p_other) const {
		return offset == p_other.offset && rotation == p_other.rotation && scale == p_other.scale;
	}
	bool is_default() const { return *this == FaceTexture(); }
	Vector2 map(const Vector2 &p_point) const;
};

Vector2 box_uv(const Vector3 &p_position, const Vector3 &p_normal);

struct Face {
	std::vector<int> verts;
	int material = 0;
	FaceTexture texture;
};

inline uint64_t edge_key(int a, int b) {
	if (a > b) {
		std::swap(a, b);
	}
	return (uint64_t(uint32_t(a)) << 32) | uint64_t(uint32_t(b));
}

struct Edge {
	int a = 0;
	int b = 0;
	std::vector<int> faces;
};

struct PolyMesh;

struct EdgeMap {
	std::vector<Edge> edges;
	std::unordered_map<uint64_t, int> index;

	explicit EdgeMap(const PolyMesh &p_mesh);
	int find(int a, int b) const;
};

struct PolyMesh {
	std::vector<Vector3> verts;
	std::vector<Face> faces;

	void clear() {
		verts.clear();
		faces.clear();
	}

	int add_vertex(const Vector3 &p_pos) {
		verts.push_back(p_pos);
		return int(verts.size()) - 1;
	}
	int add_face(std::vector<int> p_verts, int p_material = 0) {
		faces.push_back(Face{ std::move(p_verts), p_material, FaceTexture() });
		return int(faces.size()) - 1;
	}
	int add_face(std::vector<int> p_verts, const Face &p_look) {
		Face face{ std::move(p_verts), p_look.material, p_look.texture };
		faces.push_back(std::move(face));
		return int(faces.size()) - 1;
	}

	Vector3 face_normal(int p_face) const;
	Vector3 face_area_normal(int p_face) const;
	Vector3 face_center(int p_face) const;

	void triangulate_face(int p_face, std::vector<int> &r_tris) const;
	void triangulate_face(int p_face, std::vector<int> &r_tris, const Vector3 &p_normal) const;

	int face_corner(int p_face, int p_vert) const;
	bool face_has_directed_edge(int p_face, int a, int b) const;

	void remove_unused_vertices(std::vector<int> *r_remap = nullptr);
	void remove_degenerate_faces();
	void mirror(int p_axis, real_t p_merge_distance, bool p_bisect);

	std::string validate() const;
	bool is_closed_manifold() const;
};

} // namespace em
