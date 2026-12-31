#include "poly_mesh.h"

#include <godot_cpp/core/math.hpp>

#include <algorithm>
#include <cmath>
#include <unordered_set>

namespace em {

EdgeMap::EdgeMap(const PolyMesh &p_mesh) {
	for (int f = 0; f < int(p_mesh.faces.size()); f++) {
		const std::vector<int> &loop = p_mesh.faces[f].verts;
		const int n = int(loop.size());
		for (int i = 0; i < n; i++) {
			const int a = loop[i];
			const int b = loop[(i + 1) % n];
			const uint64_t key = edge_key(a, b);
			auto it = index.find(key);
			int e;
			if (it == index.end()) {
				e = int(edges.size());
				index.emplace(key, e);
				edges.push_back(Edge{ std::min(a, b), std::max(a, b), {} });
			} else {
				e = it->second;
			}
			edges[e].faces.push_back(f);
		}
	}
}

int EdgeMap::find(int a, int b) const {
	auto it = index.find(edge_key(a, b));
	return it == index.end() ? -1 : it->second;
}

Vector2 FaceTexture::map(const Vector2 &p_point) const {
	const Vector2 moved = (p_point - offset).rotated(-godot::Math::deg_to_rad(rotation));
	return Vector2(moved.x / (scale.x == 0 ? 1 : scale.x), moved.y / (scale.y == 0 ? 1 : scale.y));
}

Vector2 box_uv(const Vector3 &p_position, const Vector3 &p_normal) {
	const Vector3 size = p_normal.abs();
	if (size.x >= size.y && size.x >= size.z) {
		return p_normal.x > 0 ? Vector2(-p_position.z, -p_position.y) : Vector2(p_position.z, -p_position.y);
	}
	if (size.y >= size.z) {
		return p_normal.y > 0 ? Vector2(p_position.x, p_position.z) : Vector2(p_position.x, -p_position.z);
	}
	return p_normal.z > 0 ? Vector2(p_position.x, -p_position.y) : Vector2(-p_position.x, -p_position.y);
}

Vector3 PolyMesh::face_area_normal(int p_face) const {
	const std::vector<int> &loop = faces[p_face].verts;
	const int n = int(loop.size());
	Vector3 normal;
	for (int i = 0; i < n; i++) {
		const Vector3 &c = verts[loop[i]];
		const Vector3 &d = verts[loop[(i + 1) % n]];
		normal.x += (c.y - d.y) * (c.z + d.z);
		normal.y += (c.z - d.z) * (c.x + d.x);
		normal.z += (c.x - d.x) * (c.y + d.y);
	}
	return normal;
}

Vector3 PolyMesh::face_normal(int p_face) const {
	const Vector3 normal = face_area_normal(p_face);
	const real_t len = normal.length();
	return len > 1e-12 ? normal / len : Vector3();
}

Vector3 PolyMesh::face_center(int p_face) const {
	const std::vector<int> &loop = faces[p_face].verts;
	Vector3 sum;
	for (int v : loop) {
		sum += verts[v];
	}
	return loop.empty() ? sum : sum / real_t(loop.size());
}

namespace {

struct Point2 {
	real_t x;
	real_t y;
};

inline real_t cross2(const Point2 &o, const Point2 &a, const Point2 &b) {
	return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x);
}

inline bool point_in_triangle(const Point2 &p, const Point2 &a, const Point2 &b, const Point2 &c) {
	const real_t eps = 1e-9;
	return cross2(a, b, p) >= -eps && cross2(b, c, p) >= -eps && cross2(c, a, p) >= -eps;
}

} // namespace

void PolyMesh::triangulate_face(int p_face, std::vector<int> &r_tris) const {
	triangulate_face(p_face, r_tris, face_normal(p_face));
}

void PolyMesh::triangulate_face(int p_face, std::vector<int> &r_tris, const Vector3 &p_normal) const {
	const std::vector<int> &loop = faces[p_face].verts;
	const int n = int(loop.size());
	if (n < 3) {
		return;
	}
	if (n == 3) {
		r_tris.insert(r_tris.end(), loop.begin(), loop.end());
		return;
	}

	Vector3 u = std::abs(p_normal.x) < 0.9 ? Vector3(1, 0, 0).cross(p_normal) : Vector3(0, 1, 0).cross(p_normal);
	if (u.length_squared() < 1e-12) {
		u = Vector3(1, 0, 0);
	}
	u.normalize();
	const Vector3 v = p_normal.cross(u);

	Point2 small_points[4];
	std::vector<Point2> large_points;
	if (n > 4) {
		large_points.resize(n);
	}
	Point2 *pts = n > 4 ? large_points.data() : small_points;
	for (int i = 0; i < n; i++) {
		const Vector3 &p = verts[loop[i]];
		pts[i] = { p.dot(u), p.dot(v) };
	}

	if (n == 4) {
		bool convex = true;
		for (int i = 0; i < 4 && convex; i++) {
			convex = cross2(pts[i], pts[(i + 1) % 4], pts[(i + 2) % 4]) > 0;
		}
		if (convex) {
			const real_t d02 = verts[loop[0]].distance_squared_to(verts[loop[2]]);
			const real_t d13 = verts[loop[1]].distance_squared_to(verts[loop[3]]);
			if (d02 <= d13) {
				r_tris.insert(r_tris.end(), { loop[0], loop[1], loop[2], loop[0], loop[2], loop[3] });
			} else {
				r_tris.insert(r_tris.end(), { loop[0], loop[1], loop[3], loop[1], loop[2], loop[3] });
			}
			return;
		}
	}

	std::vector<int> remaining(n);
	for (int i = 0; i < n; i++) {
		remaining[i] = i;
	}

	int guard = n * n;
	while (remaining.size() > 3 && guard-- > 0) {
		const int count = int(remaining.size());
		bool clipped = false;
		for (int i = 0; i < count; i++) {
			const int ia = remaining[(i + count - 1) % count];
			const int ib = remaining[i];
			const int ic = remaining[(i + 1) % count];
			if (cross2(pts[ia], pts[ib], pts[ic]) <= 1e-12) {
				continue;
			}
			bool contains = false;
			for (int j = 0; j < count && !contains; j++) {
				const int ip = remaining[j];
				if (ip == ia || ip == ib || ip == ic) {
					continue;
				}
				contains = point_in_triangle(pts[ip], pts[ia], pts[ib], pts[ic]);
			}
			if (contains) {
				continue;
			}
			r_tris.insert(r_tris.end(), { loop[ia], loop[ib], loop[ic] });
			remaining.erase(remaining.begin() + i);
			clipped = true;
			break;
		}
		if (!clipped) {
			break;
		}
	}

	for (int i = 1; i + 1 < int(remaining.size()); i++) {
		r_tris.insert(r_tris.end(), { loop[remaining[0]], loop[remaining[i]], loop[remaining[i + 1]] });
	}
}

int PolyMesh::face_corner(int p_face, int p_vert) const {
	const std::vector<int> &loop = faces[p_face].verts;
	for (int i = 0; i < int(loop.size()); i++) {
		if (loop[i] == p_vert) {
			return i;
		}
	}
	return -1;
}

bool PolyMesh::face_has_directed_edge(int p_face, int a, int b) const {
	const std::vector<int> &loop = faces[p_face].verts;
	const int n = int(loop.size());
	for (int i = 0; i < n; i++) {
		if (loop[i] == a && loop[(i + 1) % n] == b) {
			return true;
		}
	}
	return false;
}

void PolyMesh::remove_unused_vertices(std::vector<int> *r_remap) {
	std::vector<int> remap(verts.size(), -1);
	for (const Face &face : faces) {
		for (int v : face.verts) {
			remap[v] = 0;
		}
	}
	std::vector<Vector3> kept;
	kept.reserve(verts.size());
	for (int i = 0; i < int(verts.size()); i++) {
		if (remap[i] == 0) {
			remap[i] = int(kept.size());
			kept.push_back(verts[i]);
		}
	}
	for (Face &face : faces) {
		for (int &v : face.verts) {
			v = remap[v];
		}
	}
	verts = std::move(kept);
	if (r_remap) {
		*r_remap = std::move(remap);
	}
}

void PolyMesh::remove_degenerate_faces() {
	std::vector<Face> kept;
	kept.reserve(faces.size());
	for (Face &face : faces) {
		std::vector<int> loop;
		loop.reserve(face.verts.size());
		for (int v : face.verts) {
			if (loop.empty() || loop.back() != v) {
				loop.push_back(v);
			}
		}
		while (loop.size() > 1 && loop.front() == loop.back()) {
			loop.pop_back();
		}
		std::unordered_set<int> distinct(loop.begin(), loop.end());
		if (distinct.size() >= 3) {
			face.verts = std::move(loop);
			kept.push_back(std::move(face));
		}
	}
	faces = std::move(kept);
}

void PolyMesh::mirror(int p_axis, real_t p_merge_distance, bool p_bisect) {
	const real_t distance = std::max<real_t>(p_merge_distance, 0);
	real_t side = -1;
	for (const Vector3 &vertex : verts) {
		if (vertex[p_axis] > distance) {
			side = 1;
			break;
		}
	}
	for (Vector3 &vertex : verts) {
		if (std::abs(vertex[p_axis]) <= distance) {
			vertex[p_axis] = 0;
		}
	}
	if (p_bisect) {
		std::unordered_map<uint64_t, int> cuts;
		for (Face &face : faces) {
			std::vector<int> kept;
			const int count = int(face.verts.size());
			for (int i = 0; i < count; i++) {
				const int from = face.verts[i];
				const int to = face.verts[(i + 1) % count];
				const real_t from_height = verts[from][p_axis] * side;
				const real_t to_height = verts[to][p_axis] * side;
				if (from_height >= 0) {
					kept.push_back(from);
				}
				if (from_height * to_height < 0) {
					auto cut = cuts.find(edge_key(from, to));
					if (cut == cuts.end()) {
						Vector3 position = verts[from].lerp(verts[to], from_height / (from_height - to_height));
						position[p_axis] = 0;
						cut = cuts.emplace(edge_key(from, to), add_vertex(position)).first;
					}
					kept.push_back(cut->second);
				}
			}
			face.verts = std::move(kept);
		}
	}
	faces.erase(std::remove_if(faces.begin(), faces.end(), [&](const Face &p_face) {
		return p_face.verts.size() < 3 || std::all_of(p_face.verts.begin(), p_face.verts.end(), [&](int p_vertex) {
			return verts[p_vertex][p_axis] == 0;
		});
	}),
			faces.end());

	const int vertex_count = int(verts.size());
	std::vector<int> mirrored(vertex_count);
	for (int i = 0; i < vertex_count; i++) {
		if (verts[i][p_axis] == 0) {
			mirrored[i] = i;
			continue;
		}
		Vector3 position = verts[i];
		position[p_axis] = -position[p_axis];
		mirrored[i] = add_vertex(position);
	}
	const int face_count = int(faces.size());
	faces.reserve(size_t(face_count) * 2);
	for (int f = 0; f < face_count; f++) {
		std::vector<int> loop(faces[f].verts.rbegin(), faces[f].verts.rend());
		for (int &vertex : loop) {
			vertex = mirrored[vertex];
		}
		add_face(std::move(loop), faces[f]);
	}
	remove_unused_vertices();
}

std::string PolyMesh::validate() const {
	for (int f = 0; f < int(faces.size()); f++) {
		const std::vector<int> &loop = faces[f].verts;
		if (loop.size() < 3) {
			return "face " + std::to_string(f) + " has fewer than 3 vertices";
		}
		std::unordered_set<int> seen;
		for (int v : loop) {
			if (v < 0 || v >= int(verts.size())) {
				return "face " + std::to_string(f) + " references missing vertex " + std::to_string(v);
			}
			if (!seen.insert(v).second) {
				return "face " + std::to_string(f) + " repeats vertex " + std::to_string(v);
			}
		}
	}
	return std::string();
}

bool PolyMesh::is_closed_manifold() const {
	std::unordered_map<uint64_t, int> directed;
	for (const Face &face : faces) {
		const int n = int(face.verts.size());
		for (int i = 0; i < n; i++) {
			const uint64_t key = (uint64_t(uint32_t(face.verts[i])) << 32) | uint32_t(face.verts[(i + 1) % n]);
			if (++directed[key] > 1) {
				return false;
			}
		}
	}
	for (const auto &entry : directed) {
		const uint32_t a = uint32_t(entry.first >> 32);
		const uint32_t b = uint32_t(entry.first & 0xffffffff);
		const uint64_t twin = (uint64_t(b) << 32) | a;
		if (directed.find(twin) == directed.end()) {
			return false;
		}
	}
	return !faces.empty();
}

} // namespace em
