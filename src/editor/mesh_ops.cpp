#include "mesh_ops.h"

#include <godot_cpp/core/error_macros.hpp>
#include <godot_cpp/core/math.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <map>
#include <numeric>
#include <set>
#include <unordered_map>
#include <unordered_set>

namespace em::ops {

namespace {

inline uint64_t directed_key(int a, int b) {
	return (uint64_t(uint32_t(a)) << 32) | uint64_t(uint32_t(b));
}

std::vector<int> unique_valid_faces(const PolyMesh &p_mesh, const std::vector<int> &p_faces) {
	std::vector<int> out;
	std::unordered_set<int> seen;
	for (int f : p_faces) {
		if (f >= 0 && f < int(p_mesh.faces.size()) && seen.insert(f).second) {
			out.push_back(f);
		}
	}
	return out;
}

struct DisjointSet {
	std::vector<int> parent;
	explicit DisjointSet(int n) :
			parent(n) {
		std::iota(parent.begin(), parent.end(), 0);
	}
	int find(int x) {
		while (parent[x] != x) {
			parent[x] = parent[parent[x]];
			x = parent[x];
		}
		return x;
	}
	void unite(int a, int b) {
		parent[find(a)] = find(b);
	}
};

std::unordered_map<int, Vector3> vertex_normals(const PolyMesh &p_mesh, const std::vector<int> &p_faces) {
	std::unordered_map<int, Vector3> normals;
	for (int f : p_faces) {
		const Vector3 n = p_mesh.face_area_normal(f);
		for (int v : p_mesh.faces[f].verts) {
			normals[v] += n;
		}
	}
	for (auto &entry : normals) {
		entry.second = entry.second.length_squared() > 1e-20 ? entry.second.normalized() : Vector3();
	}
	return normals;
}

struct BoundaryEdge {
	int a;
	int b;
	int face;
};

std::vector<BoundaryEdge> region_boundary(const PolyMesh &p_mesh, const std::vector<int> &p_faces) {
	std::unordered_set<uint64_t> walked;
	for (int f : p_faces) {
		const std::vector<int> &loop = p_mesh.faces[f].verts;
		const int n = int(loop.size());
		for (int i = 0; i < n; i++) {
			walked.insert(directed_key(loop[i], loop[(i + 1) % n]));
		}
	}
	std::vector<BoundaryEdge> boundary;
	for (int f : p_faces) {
		const std::vector<int> &loop = p_mesh.faces[f].verts;
		const int n = int(loop.size());
		for (int i = 0; i < n; i++) {
			const int a = loop[i];
			const int b = loop[(i + 1) % n];
			if (walked.find(directed_key(b, a)) == walked.end()) {
				boundary.push_back({ a, b, f });
			}
		}
	}
	return boundary;
}

void remap_indices(std::vector<int> &r_indices, const std::vector<int> &p_remap) {
	std::vector<int> out;
	out.reserve(r_indices.size());
	for (int v : r_indices) {
		if (v >= 0 && v < int(p_remap.size()) && p_remap[v] >= 0) {
			out.push_back(p_remap[v]);
		}
	}
	r_indices = std::move(out);
}

} // namespace

void transform_vertices(PolyMesh &r_mesh, const std::vector<int> &p_verts, const godot::Transform3D &p_transform) {
	std::vector<int> unique_vertices = p_verts;
	std::sort(unique_vertices.begin(), unique_vertices.end());
	unique_vertices.erase(std::unique(unique_vertices.begin(), unique_vertices.end()), unique_vertices.end());
	for (int vertex : unique_vertices) {
		ERR_CONTINUE(vertex < 0 || vertex >= int(r_mesh.verts.size()));
		r_mesh.verts[vertex] = p_transform.xform(r_mesh.verts[vertex]);
	}
}

std::vector<int> extrude_faces(PolyMesh &r_mesh, const std::vector<int> &p_faces, real_t p_distance, std::vector<int> *r_moved_verts) {
	const std::vector<int> faces = unique_valid_faces(r_mesh, p_faces);
	if (faces.empty()) {
		return faces;
	}

	std::unordered_map<int, int> vert_slot;
	std::vector<int> region_verts;
	for (int f : faces) {
		for (int v : r_mesh.faces[f].verts) {
			if (vert_slot.emplace(v, int(region_verts.size())).second) {
				region_verts.push_back(v);
			}
		}
	}
	DisjointSet sets(int(region_verts.size()));
	for (int f : faces) {
		const std::vector<int> &loop = r_mesh.faces[f].verts;
		for (int i = 1; i < int(loop.size()); i++) {
			sets.unite(vert_slot[loop[0]], vert_slot[loop[i]]);
		}
	}
	std::unordered_map<int, Vector3> region_normal;
	for (int f : faces) {
		region_normal[sets.find(vert_slot[r_mesh.faces[f].verts[0]])] += r_mesh.face_area_normal(f);
	}
	for (auto &entry : region_normal) {
		entry.second = entry.second.length_squared() > 1e-20 ? entry.second.normalized() : Vector3();
	}

	const std::vector<BoundaryEdge> boundary = region_boundary(r_mesh, faces);

	std::unordered_map<int, int> duplicate;
	std::vector<int> moved;
	for (int v : region_verts) {
		const Vector3 offset = region_normal[sets.find(vert_slot[v])] * p_distance;
		const int copy = r_mesh.add_vertex(r_mesh.verts[v] + offset);
		duplicate.emplace(v, copy);
		moved.push_back(copy);
	}
	for (int f : faces) {
		for (int &v : r_mesh.faces[f].verts) {
			v = duplicate[v];
		}
	}
	for (const BoundaryEdge &edge : boundary) {
		r_mesh.add_face({ edge.a, edge.b, duplicate[edge.b], duplicate[edge.a] }, r_mesh.faces[edge.face]);
	}

	std::vector<int> remap;
	r_mesh.remove_unused_vertices(&remap);
	if (r_moved_verts) {
		remap_indices(moved, remap);
		*r_moved_verts = std::move(moved);
	}
	return faces;
}

std::vector<EdgeRef> extrude_edges(PolyMesh &r_mesh, const std::vector<EdgeRef> &p_edges, const Vector3 &p_offset, std::vector<int> *r_new_verts) {
	const EdgeMap edges(r_mesh);
	std::unordered_map<int, int> duplicate;
	std::unordered_set<uint64_t> done;
	std::vector<EdgeRef> result;
	std::vector<int> new_verts;

	auto copy_of = [&](int v) {
		auto it = duplicate.find(v);
		if (it != duplicate.end()) {
			return it->second;
		}
		const int copy = r_mesh.add_vertex(r_mesh.verts[v] + p_offset);
		duplicate.emplace(v, copy);
		new_verts.push_back(copy);
		return copy;
	};

	for (const EdgeRef &ref : p_edges) {
		const int e = edges.find(ref.a, ref.b);
		if (e < 0 || edges.edges[e].faces.size() != 1 || !done.insert(edge_key(ref.a, ref.b)).second) {
			continue;
		}
		const int face = edges.edges[e].faces[0];
		int a = ref.a;
		int b = ref.b;
		if (!r_mesh.face_has_directed_edge(face, a, b)) {
			std::swap(a, b);
		}
		const int a2 = copy_of(a);
		const int b2 = copy_of(b);
		r_mesh.add_face({ b, a, a2, b2 }, r_mesh.faces[face]);
		result.push_back({ a2, b2 });
	}
	if (r_new_verts) {
		*r_new_verts = std::move(new_verts);
	}
	return result;
}

namespace {

void inset_region(PolyMesh &r_mesh, const std::vector<int> &p_faces, real_t p_thickness, real_t p_depth) {
	const std::vector<BoundaryEdge> boundary = region_boundary(r_mesh, p_faces);
	const std::unordered_map<int, Vector3> normals = vertex_normals(r_mesh, p_faces);

	std::unordered_map<int, int> next_of;
	std::unordered_map<int, int> prev_of;
	for (const BoundaryEdge &edge : boundary) {
		next_of.emplace(edge.a, edge.b);
		prev_of.emplace(edge.b, edge.a);
	}

	std::unordered_set<int> interior;
	for (int f : p_faces) {
		for (int v : r_mesh.faces[f].verts) {
			if (next_of.find(v) == next_of.end()) {
				interior.insert(v);
			}
		}
	}
	for (int v : interior) {
		r_mesh.verts[v] += normals.at(v) * p_depth;
	}

	std::unordered_map<int, int> inner;
	for (const auto &entry : next_of) {
		const int v = entry.first;
		const Vector3 pos = r_mesh.verts[v];
		const Vector3 normal = normals.at(v);
		const Vector3 d1 = (pos - r_mesh.verts[prev_of.at(v)]).normalized();
		const Vector3 d2 = (r_mesh.verts[entry.second] - pos).normalized();
		const Vector3 in1 = normal.cross(d1).normalized();
		const Vector3 in2 = normal.cross(d2).normalized();
		Vector3 dir = in1 + in2;
		dir = dir.length_squared() > 1e-12 ? dir.normalized() : in1;
		const real_t scale = p_thickness / std::max<real_t>(dir.dot(in1), 0.2f);
		inner.emplace(v, r_mesh.add_vertex(pos + dir * scale + normal * p_depth));
	}

	for (int f : p_faces) {
		for (int &v : r_mesh.faces[f].verts) {
			auto it = inner.find(v);
			if (it != inner.end()) {
				v = it->second;
			}
		}
	}
	for (const BoundaryEdge &edge : boundary) {
		r_mesh.add_face({ edge.a, edge.b, inner.at(edge.b), inner.at(edge.a) }, r_mesh.faces[edge.face]);
	}
}

} // namespace

std::vector<int> inset_faces(PolyMesh &r_mesh, const std::vector<int> &p_faces, real_t p_thickness, real_t p_depth, bool p_individual) {
	const std::vector<int> faces = unique_valid_faces(r_mesh, p_faces);
	if (faces.empty()) {
		return faces;
	}
	if (p_individual) {
		for (int f : faces) {
			inset_region(r_mesh, { f }, p_thickness, p_depth);
		}
	} else {
		inset_region(r_mesh, faces, p_thickness, p_depth);
	}
	r_mesh.remove_unused_vertices();
	return faces;
}

namespace {

struct VertexFan {
	std::vector<int> faces;
	std::vector<int> out_vert;
	std::vector<int> in_vert;
};

bool build_fan(const PolyMesh &p_mesh, const std::vector<int> &p_vertex_faces, int p_vert, VertexFan &r_fan) {
	std::unordered_map<int, int> face_by_out;
	std::unordered_map<int, int> in_of_face;
	std::unordered_map<int, int> out_of_face;
	for (int f : p_vertex_faces) {
		const std::vector<int> &loop = p_mesh.faces[f].verts;
		const int n = int(loop.size());
		const int corner = p_mesh.face_corner(f, p_vert);
		const int out = loop[(corner + 1) % n];
		const int in = loop[(corner + n - 1) % n];
		if (!face_by_out.emplace(out, f).second) {
			return false;
		}
		out_of_face[f] = out;
		in_of_face[f] = in;
	}
	const int count = int(p_vertex_faces.size());
	if (count < 3) {
		return false;
	}
	int face = p_vertex_faces[0];
	for (int i = 0; i < count; i++) {
		r_fan.faces.push_back(face);
		r_fan.out_vert.push_back(out_of_face[face]);
		r_fan.in_vert.push_back(in_of_face[face]);
		auto next = face_by_out.find(in_of_face[face]);
		if (next == face_by_out.end()) {
			return false;
		}
		face = next->second;
	}
	return face == p_vertex_faces[0];
}

inline uint64_t corner_key(int face, int vert) {
	return directed_key(face, vert);
}

} // namespace

// Puts the middle of a beveled cube corner on the sphere through its edges.
constexpr real_t HUB_BULGE = 0.2f;

std::vector<int> bevel_edges(PolyMesh &r_mesh, const std::vector<EdgeRef> &p_edges, real_t p_width, int p_segments, int *r_skipped) {
	const int segments = std::clamp(p_segments, 1, 64);
	int skipped = 0;
	const EdgeMap edge_map(r_mesh);

	std::vector<std::vector<int>> vertex_faces(r_mesh.verts.size());
	for (int f = 0; f < int(r_mesh.faces.size()); f++) {
		for (int v : r_mesh.faces[f].verts) {
			vertex_faces[v].push_back(f);
		}
	}

	std::unordered_set<uint64_t> bevel;
	std::vector<EdgeRef> candidates;
	for (const EdgeRef &ref : p_edges) {
		const int e = edge_map.find(ref.a, ref.b);
		if (e < 0 || bevel.count(edge_key(ref.a, ref.b))) {
			continue;
		}
		const Edge &edge = edge_map.edges[e];
		if (edge.faces.size() != 2 || r_mesh.face_has_directed_edge(edge.faces[0], ref.a, ref.b) == r_mesh.face_has_directed_edge(edge.faces[1], ref.a, ref.b)) {
			skipped++;
			continue;
		}
		bevel.insert(edge_key(ref.a, ref.b));
		candidates.push_back(ref);
	}

	std::unordered_map<int, VertexFan> fans;
	std::unordered_set<int> bad_verts;
	for (const EdgeRef &ref : candidates) {
		for (int v : { ref.a, ref.b }) {
			if (fans.count(v) || bad_verts.count(v)) {
				continue;
			}
			VertexFan fan;
			if (build_fan(r_mesh, vertex_faces[v], v, fan)) {
				fans.emplace(v, std::move(fan));
			} else {
				bad_verts.insert(v);
			}
		}
	}
	std::vector<EdgeRef> edges;
	for (const EdgeRef &ref : candidates) {
		if (bad_verts.count(ref.a) || bad_verts.count(ref.b)) {
			bevel.erase(edge_key(ref.a, ref.b));
			skipped++;
		} else {
			edges.push_back(ref);
		}
	}
	if (r_skipped) {
		*r_skipped = skipped;
	}
	if (edges.empty()) {
		return {};
	}

	const std::vector<Vector3> original = r_mesh.verts;
	const real_t min_sin = 0.1f;

	auto slide = [&](int v, int p_toward, int p_beveled) {
		const Vector3 dir = original[p_toward] - original[v];
		const real_t len = dir.length();
		const Vector3 unit = len > 1e-12 ? dir / len : Vector3();
		const Vector3 bev = (original[p_beveled] - original[v]).normalized();
		const real_t sin_angle = std::max(unit.cross(bev).length(), min_sin);
		const real_t t = std::min(p_width / sin_angle, len * 0.49f);
		return original[v] + unit * t;
	};

	std::unordered_map<uint64_t, std::vector<int>> corner_repl;
	std::unordered_map<uint64_t, int> side_after;
	std::unordered_map<uint64_t, int> side_before;
	std::vector<std::vector<int>> caps;
	std::unordered_map<int, bool> straight_at;
	std::map<std::array<int, 3>, std::vector<int>> profiles;

	auto profile = [&](int v, int from, int to, bool straight, const Vector3 &c) {
		const std::array<int, 3> key = { v, std::min(from, to), std::max(from, to) };
		auto it = profiles.find(key);
		if (it == profiles.end()) {
			const Vector3 a = r_mesh.verts[key[1]];
			const Vector3 b = r_mesh.verts[key[2]];
			std::vector<int> points = { key[1] };
			for (int i = 1; i < segments; i++) {
				const real_t t = real_t(i) / segments;
				const real_t theta = t * real_t(1.5707963267948966);
				points.push_back(r_mesh.add_vertex(straight ? a.lerp(b, t) : c + (a - c) * (1 - std::sin(theta)) + (b - c) * (1 - std::cos(theta))));
			}
			points.push_back(key[2]);
			it = profiles.emplace(key, std::move(points)).first;
		}
		std::vector<int> points = it->second;
		if (from != key[1]) {
			std::reverse(points.begin(), points.end());
		}
		return points;
	};
	auto reversed = [](std::vector<int> p_points) {
		std::reverse(p_points.begin(), p_points.end());
		return p_points;
	};

	for (auto &entry : fans) {
		const int v = entry.first;
		const VertexFan &fan = entry.second;
		const int m = int(fan.faces.size());

		std::vector<int> beveled;
		for (int i = 0; i < m; i++) {
			if (bevel.count(edge_key(v, fan.out_vert[i]))) {
				beveled.push_back(i);
			}
		}
		const int k = int(beveled.size());
		if (k == 0) {
			continue;
		}

		if (k == 1) {
			const int z = beveled[0];
			auto at = [&](int i) { return (z + i) % m; };
			const int bev_u = fan.out_vert[at(0)];
			const int left = r_mesh.add_vertex(slide(v, fan.in_vert[at(0)], bev_u));
			const int right = r_mesh.add_vertex(slide(v, fan.out_vert[at(m - 1)], bev_u));
			corner_repl[corner_key(fan.faces[at(0)], v)] = { left };
			corner_repl[corner_key(fan.faces[at(m - 1)], v)] = { right };
			const std::vector<int> end = reversed(profile(v, left, right, m > 3, original[v]));
			if (m == 3) {
				corner_repl[corner_key(fan.faces[at(1)], v)] = end;
			} else {
				corner_repl[corner_key(fan.faces[at(1)], v)] = { v, left };
				corner_repl[corner_key(fan.faces[at(m - 2)], v)] = { right, v };
				std::vector<int> cap = end;
				cap.push_back(v);
				caps.push_back(std::move(cap));
			}
			straight_at[v] = m > 3;
			side_after[directed_key(v, bev_u)] = left;
			side_before[directed_key(v, bev_u)] = right;
			continue;
		}

		std::vector<int> sector_verts(k);
		for (int j = 0; j < k; j++) {
			const int start = beveled[j];
			const int end = beveled[(j + 1) % k];
			const int count = ((end - start) % m + m) % m;
			Vector3 pos;
			if (count == 1) {
				const Vector3 d1 = (original[fan.out_vert[start]] - original[v]).normalized();
				const Vector3 d2 = (original[fan.in_vert[start]] - original[v]).normalized();
				Vector3 bisector = d1 + d2;
				bisector = bisector.length_squared() > 1e-12 ? bisector.normalized() : d1.cross(r_mesh.face_normal(fan.faces[start])).normalized();
				const real_t cos_angle = std::clamp<real_t>(d1.dot(d2), -1, 1);
				const real_t sin_half = std::max<real_t>(std::sqrt((1 - cos_angle) * 0.5f), min_sin);
				real_t dist = p_width / sin_half;
				const real_t along = std::max<real_t>(bisector.dot(d1), 1e-3f);
				const real_t limit = 0.49f * std::min((original[fan.out_vert[start]] - original[v]).length(), (original[fan.in_vert[start]] - original[v]).length());
				dist = std::min(dist, limit / along);
				pos = original[v] + bisector * dist;
			} else {
				Vector3 dir;
				real_t shortest = 1e30f;
				for (int i = 1; i < count; i++) {
					const Vector3 e = original[fan.out_vert[(start + i) % m]] - original[v];
					shortest = std::min(shortest, e.length());
					dir += e.normalized();
				}
				dir = dir.length_squared() > 1e-12 ? dir.normalized() : Vector3();
				const Vector3 bev = (original[fan.out_vert[start]] - original[v]).normalized();
				const real_t sin_angle = std::max(dir.cross(bev).length(), min_sin);
				pos = original[v] + dir * std::min(p_width / sin_angle, shortest * 0.49f);
			}
			sector_verts[j] = r_mesh.add_vertex(pos);
			for (int i = 0; i < count; i++) {
				corner_repl[corner_key(fan.faces[(start + i) % m], v)] = { sector_verts[j] };
			}
		}
		for (int j = 0; j < k; j++) {
			const int u = fan.out_vert[beveled[j]];
			side_after[directed_key(v, u)] = sector_verts[j];
			side_before[directed_key(v, u)] = sector_verts[(j + k - 1) % k];
		}
		straight_at[v] = false;
		if (k < 3) {
			continue;
		}
		std::vector<int> boundary;
		Vector3 center;
		for (int j = 1; j <= k; j++) {
			const int after = sector_verts[j % k];
			const int before = sector_verts[j - 1];
			const Vector3 along = (original[fan.out_vert[beveled[j % k]]] - original[v]).normalized();
			const Vector3 middle = (r_mesh.verts[after] + r_mesh.verts[before]) * 0.5f;
			const std::vector<int> side = reversed(profile(v, after, before, false, original[v] + along * along.dot(middle - original[v])));
			boundary.insert(boundary.end(), side.begin(), side.end() - 1);
			center += (r_mesh.verts[side[segments / 2]] + r_mesh.verts[side[(segments + 1) / 2]]) * 0.5f;
		}
		if (segments == 1) {
			caps.push_back(std::move(boundary));
			continue;
		}
		const int hub = r_mesh.add_vertex((center / real_t(k)).lerp(original[v], HUB_BULGE));
		for (size_t i = 0; i < boundary.size(); i++) {
			caps.push_back({ boundary[i], boundary[(i + 1) % boundary.size()], hub });
		}
	}

	for (int f = 0; f < int(r_mesh.faces.size()); f++) {
		std::vector<int> loop;
		for (int v : r_mesh.faces[f].verts) {
			auto it = corner_repl.find(corner_key(f, v));
			if (it == corner_repl.end()) {
				loop.push_back(v);
			} else {
				loop.insert(loop.end(), it->second.begin(), it->second.end());
			}
		}
		r_mesh.faces[f].verts = std::move(loop);
	}

	std::vector<int> result;
	for (const EdgeRef &ref : edges) {
		const int v = ref.a;
		const int u = ref.b;
		const int e = edge_map.find(v, u);
		const int look = edge_map.edges[e].faces[0];
		const std::vector<int> p = profile(v, side_after.at(directed_key(v, u)), side_before.at(directed_key(v, u)), straight_at[v], original[v]);
		const std::vector<int> q = profile(u, side_before.at(directed_key(u, v)), side_after.at(directed_key(u, v)), straight_at[u], original[u]);
		for (int i = 0; i < segments; i++) {
			result.push_back(r_mesh.add_face({ q[i], p[i], p[i + 1], q[i + 1] }, r_mesh.faces[look]));
		}
	}
	for (std::vector<int> &cap : caps) {
		r_mesh.add_face(std::move(cap));
	}

	r_mesh.remove_unused_vertices();
	return result;
}

std::vector<int> bevel_vertices(PolyMesh &r_mesh, const std::vector<int> &p_verts, real_t p_width, int p_segments, int *r_skipped) {
	const int segments = std::clamp(p_segments, 1, 64);
	std::vector<std::vector<int>> vertex_faces(r_mesh.verts.size());
	for (int f = 0; f < int(r_mesh.faces.size()); f++) {
		for (int v : r_mesh.faces[f].verts) {
			vertex_faces[v].push_back(f);
		}
	}
	const std::vector<Vector3> original = r_mesh.verts;
	std::unordered_set<int> seen;
	std::unordered_map<uint64_t, std::vector<int>> corners;
	std::vector<int> new_verts;
	std::vector<std::pair<std::vector<int>, int>> caps;
	int skipped = 0;
	for (int v : p_verts) {
		if (v < 0 || v >= int(vertex_faces.size()) || !seen.insert(v).second) {
			continue;
		}
		std::unordered_map<int, int> face_by_out;
		std::unordered_map<int, int> face_by_in;
		bool usable = !vertex_faces[v].empty();
		auto neighbour = [&](int p_face, int p_step) {
			const std::vector<int> &loop = r_mesh.faces[p_face].verts;
			const int count = int(loop.size());
			return loop[(r_mesh.face_corner(p_face, v) + p_step + count) % count];
		};
		for (int f : vertex_faces[v]) {
			usable = face_by_out.emplace(neighbour(f, 1), f).second && face_by_in.emplace(neighbour(f, -1), f).second && usable;
		}
		int face = usable ? vertex_faces[v][0] : -1;
		bool open = false;
		for (int f : vertex_faces[v]) {
			if (usable && !face_by_in.count(neighbour(f, 1))) {
				face = f;
				open = true;
			}
		}
		std::vector<int> fan;
		while (face >= 0 && fan.size() < vertex_faces[v].size()) {
			fan.push_back(face);
			const auto next = face_by_out.find(neighbour(face, -1));
			face = next == face_by_out.end() ? -1 : next->second;
		}
		if (fan.empty() || fan.size() != vertex_faces[v].size() || (!open && fan.size() < 3)) {
			skipped++;
			continue;
		}

		std::unordered_map<int, int> on_edge;
		auto point_toward = [&](int p_other) {
			const auto found = on_edge.find(p_other);
			if (found != on_edge.end()) {
				return found->second;
			}
			const Vector3 along = original[p_other] - original[v];
			const real_t length = along.length();
			const int point = r_mesh.add_vertex(original[v] + (length > 1e-12 ? along * (std::min(p_width, length * 0.49f) / length) : Vector3()));
			on_edge.emplace(p_other, point);
			new_verts.push_back(point);
			return point;
		};
		std::vector<int> outline;
		Vector3 middles;
		for (int f : fan) {
			const int out_point = point_toward(neighbour(f, 1));
			const int in_point = point_toward(neighbour(f, -1));
			std::vector<int> arc = { out_point };
			const Vector3 a = r_mesh.verts[out_point];
			const Vector3 b = r_mesh.verts[in_point];
			for (int i = 1; i < segments; i++) {
				const real_t angle = real_t(1.5707963267948966) * i / segments;
				arc.push_back(r_mesh.add_vertex(original[v] + (a - original[v]) * (1 - std::sin(angle)) + (b - original[v]) * (1 - std::cos(angle))));
				new_verts.push_back(arc.back());
			}
			arc.push_back(in_point);
			middles += (r_mesh.verts[arc[segments / 2]] + r_mesh.verts[arc[(segments + 1) / 2]]) * 0.5f;
			outline.insert(outline.end(), arc.begin(), arc.end() - 1);
			corners[directed_key(f, v)] = std::vector<int>(arc.rbegin(), arc.rend());
		}
		if (open) {
			outline.push_back(point_toward(neighbour(fan.back(), -1)));
		}
		if (fan.size() < 2) {
			continue;
		}
		if (segments == 1 || open) {
			caps.push_back({ std::move(outline), fan[0] });
			continue;
		}
		const int hub = r_mesh.add_vertex(middles / real_t(fan.size()));
		new_verts.push_back(hub);
		for (size_t i = 0; i < outline.size(); i++) {
			caps.push_back({ { outline[i], outline[(i + 1) % outline.size()], hub }, fan[0] });
		}
	}
	if (r_skipped) {
		*r_skipped = skipped;
	}
	for (int f = 0; f < int(r_mesh.faces.size()); f++) {
		std::vector<int> loop;
		for (int v : r_mesh.faces[f].verts) {
			const auto corner = corners.find(directed_key(f, v));
			if (corner == corners.end()) {
				loop.push_back(v);
			} else {
				loop.insert(loop.end(), corner->second.begin(), corner->second.end());
			}
		}
		r_mesh.faces[f].verts = std::move(loop);
	}
	for (auto &cap : caps) {
		r_mesh.add_face(std::move(cap.first), r_mesh.faces[cap.second]);
	}
	if (!corners.empty()) {
		std::vector<int> remap;
		r_mesh.remove_unused_vertices(&remap);
		remap_indices(new_verts, remap);
	}
	return new_verts;
}

namespace {

bool across_quad(const PolyMesh &p_mesh, int p_face, const EdgeRef &p_edge, EdgeRef &r_next) {
	const std::vector<int> &loop = p_mesh.faces[p_face].verts;
	if (loop.size() != 4) {
		return false;
	}
	for (int i = 0; i < 4; i++) {
		if (loop[i] == p_edge.a && loop[(i + 1) % 4] == p_edge.b) {
			r_next = { loop[(i + 3) % 4], loop[(i + 2) % 4] };
			return true;
		}
		if (loop[i] == p_edge.b && loop[(i + 1) % 4] == p_edge.a) {
			r_next = { loop[(i + 2) % 4], loop[(i + 3) % 4] };
			return true;
		}
	}
	return false;
}

struct RingQuad {
	int face;
	EdgeRef first;
	EdgeRef second;
};

} // namespace

std::vector<EdgeRef> loop_cut(PolyMesh &r_mesh, const EdgeRef &p_start, int p_cuts, real_t p_slide) {
	const int cuts = std::clamp(p_cuts, 1, 64);
	const real_t slide = std::clamp<real_t>(p_slide, -0.99f, 0.99f);
	const EdgeMap edge_map(r_mesh);
	const int start = edge_map.find(p_start.a, p_start.b);
	if (start < 0) {
		return {};
	}

	std::unordered_map<uint64_t, EdgeRef> ring_edges = { { edge_key(p_start.a, p_start.b), p_start } };
	std::vector<RingQuad> quads;
	std::unordered_set<int> ring_faces;

	for (int face : edge_map.edges[start].faces) {
		EdgeRef edge = p_start;
		while (!ring_faces.count(face)) {
			EdgeRef next;
			if (!across_quad(r_mesh, face, edge, next)) {
				break;
			}
			ring_faces.insert(face);
			quads.push_back({ face, edge, next });
			if (ring_edges.count(edge_key(next.a, next.b))) {
				break;
			}
			ring_edges.emplace(edge_key(next.a, next.b), next);
			const int e = edge_map.find(next.a, next.b);
			if (edge_map.edges[e].faces.size() != 2) {
				break;
			}
			face = edge_map.edges[e].faces[0] == face ? edge_map.edges[e].faces[1] : edge_map.edges[e].faces[0];
			edge = next;
		}
	}
	if (quads.empty()) {
		return {};
	}

	std::unordered_map<uint64_t, std::vector<int>> cut_verts;
	for (const auto &entry : ring_edges) {
		const EdgeRef &edge = entry.second;
		const Vector3 a = r_mesh.verts[edge.a];
		const Vector3 b = r_mesh.verts[edge.b];
		std::vector<int> verts;
		for (int j = 1; j <= cuts; j++) {
			verts.push_back(r_mesh.add_vertex(a.lerp(b, (real_t(j) + slide) / real_t(cuts + 1))));
		}
		cut_verts.emplace(entry.first, std::move(verts));
	}

	auto points_between = [&](int p_from, int p_to) {
		const EdgeRef &edge = ring_edges.at(edge_key(p_from, p_to));
		std::vector<int> points = cut_verts.at(edge_key(p_from, p_to));
		if (edge.a != p_from) {
			std::reverse(points.begin(), points.end());
		}
		return points;
	};

	std::vector<EdgeRef> result;
	std::vector<Face> added;
	for (const RingQuad &quad : quads) {
		const std::vector<int> loop = r_mesh.faces[quad.face].verts;
		int i = 0;
		while (!(edge_key(loop[i], loop[(i + 1) % 4]) == edge_key(quad.first.a, quad.first.b))) {
			i++;
		}
		const int p0 = loop[i];
		const int p1 = loop[(i + 1) % 4];
		const int p2 = loop[(i + 2) % 4];
		const int p3 = loop[(i + 3) % 4];
		std::vector<int> x = points_between(p0, p1);
		std::vector<int> y = points_between(p3, p2);
		x.insert(x.begin(), p0);
		x.push_back(p1);
		y.insert(y.begin(), p3);
		y.push_back(p2);
		for (int k = 0; k <= cuts; k++) {
			std::vector<int> sub = { x[k], x[k + 1], y[k + 1], y[k] };
			if (k == 0) {
				r_mesh.faces[quad.face].verts = std::move(sub);
			} else {
				added.push_back(Face{ std::move(sub), r_mesh.faces[quad.face].material, r_mesh.faces[quad.face].texture });
			}
			if (k > 0) {
				result.push_back({ x[k], y[k] });
			}
		}
	}

	for (int f = 0; f < int(r_mesh.faces.size()); f++) {
		if (ring_faces.count(f)) {
			continue;
		}
		const std::vector<int> &loop = r_mesh.faces[f].verts;
		const int n = int(loop.size());
		std::vector<int> expanded;
		for (int i = 0; i < n; i++) {
			expanded.push_back(loop[i]);
			if (ring_edges.count(edge_key(loop[i], loop[(i + 1) % n]))) {
				const std::vector<int> points = points_between(loop[i], loop[(i + 1) % n]);
				expanded.insert(expanded.end(), points.begin(), points.end());
			}
		}
		r_mesh.faces[f].verts = std::move(expanded);
	}
	for (Face &face : added) {
		r_mesh.faces.push_back(std::move(face));
	}
	return result;
}

void delete_faces(PolyMesh &r_mesh, const std::vector<int> &p_faces) {
	std::vector<char> remove(r_mesh.faces.size(), 0);
	for (int f : p_faces) {
		if (f >= 0 && f < int(remove.size())) {
			remove[f] = 1;
		}
	}
	std::vector<Face> kept;
	for (int f = 0; f < int(r_mesh.faces.size()); f++) {
		if (!remove[f]) {
			kept.push_back(std::move(r_mesh.faces[f]));
		}
	}
	r_mesh.faces = std::move(kept);
	r_mesh.remove_unused_vertices();
}

void delete_vertices(PolyMesh &r_mesh, const std::vector<int> &p_verts) {
	const std::unordered_set<int> verts(p_verts.begin(), p_verts.end());
	std::vector<int> faces;
	for (int f = 0; f < int(r_mesh.faces.size()); f++) {
		for (int v : r_mesh.faces[f].verts) {
			if (verts.count(v)) {
				faces.push_back(f);
				break;
			}
		}
	}
	delete_faces(r_mesh, faces);
}

void delete_edges(PolyMesh &r_mesh, const std::vector<EdgeRef> &p_edges) {
	const EdgeMap edge_map(r_mesh);
	std::vector<int> faces;
	for (const EdgeRef &ref : p_edges) {
		const int e = edge_map.find(ref.a, ref.b);
		if (e >= 0) {
			faces.insert(faces.end(), edge_map.edges[e].faces.begin(), edge_map.edges[e].faces.end());
		}
	}
	delete_faces(r_mesh, faces);
}

void flip_faces(PolyMesh &r_mesh, const std::vector<int> &p_faces) {
	for (int f : unique_valid_faces(r_mesh, p_faces)) {
		std::reverse(r_mesh.faces[f].verts.begin(), r_mesh.faces[f].verts.end());
	}
}

void set_face_material(PolyMesh &r_mesh, const std::vector<int> &p_faces, int p_material) {
	for (int f : unique_valid_faces(r_mesh, p_faces)) {
		r_mesh.faces[f].material = std::max(0, p_material);
	}
}

void set_face_texture(PolyMesh &r_mesh, const std::vector<int> &p_faces, const FaceTexture &p_texture) {
	for (int f : unique_valid_faces(r_mesh, p_faces)) {
		r_mesh.faces[f].texture = p_texture;
	}
}

void fit_face_texture(PolyMesh &r_mesh, const std::vector<int> &p_faces, real_t p_uv_scale) {
	const real_t uv_scale = p_uv_scale == 0 ? 1 : p_uv_scale;
	for (int f : unique_valid_faces(r_mesh, p_faces)) {
		Face &face = r_mesh.faces[f];
		const real_t angle = godot::Math::deg_to_rad(face.texture.rotation);
		const Vector3 normal = r_mesh.face_normal(f);
		Vector2 low = box_uv(r_mesh.verts[face.verts[0]], normal).rotated(-angle);
		Vector2 high = low;
		for (int v : face.verts) {
			const Vector2 point = box_uv(r_mesh.verts[v], normal).rotated(-angle);
			low = low.min(point);
			high = high.max(point);
		}
		const Vector2 size = (high - low) / uv_scale;
		face.texture.scale = Vector2(size.x > 1e-6 ? size.x : 1, size.y > 1e-6 ? size.y : 1);
		face.texture.offset = low.rotated(angle);
	}
}

void delete_only_faces(PolyMesh &r_mesh, const std::vector<int> &p_faces) {
	std::vector<char> remove(r_mesh.faces.size(), 0);
	for (int f : p_faces) {
		if (f >= 0 && f < int(remove.size())) {
			remove[f] = 1;
		}
	}
	std::vector<Face> kept;
	for (int f = 0; f < int(r_mesh.faces.size()); f++) {
		if (!remove[f]) {
			kept.push_back(std::move(r_mesh.faces[f]));
		}
	}
	r_mesh.faces = std::move(kept);
}

namespace {

void normalize_loop(std::vector<int> p_loop, std::vector<std::vector<int>> &r_out) {
	std::vector<int> loop;
	for (int v : p_loop) {
		if (loop.empty() || loop.back() != v) {
			loop.push_back(v);
		}
	}
	while (loop.size() > 1 && loop.front() == loop.back()) {
		loop.pop_back();
	}
	const int n = int(loop.size());
	for (int i = 0; i < n; i++) {
		for (int j = i + 1; j < n; j++) {
			if (loop[i] != loop[j]) {
				continue;
			}
			std::vector<int> inner(loop.begin() + i, loop.begin() + j);
			std::vector<int> outer(loop.begin() + j, loop.end());
			outer.insert(outer.end(), loop.begin(), loop.begin() + i);
			normalize_loop(std::move(inner), r_out);
			normalize_loop(std::move(outer), r_out);
			return;
		}
	}
	if (n >= 3) {
		r_out.push_back(std::move(loop));
	}
}

void normalize_faces(PolyMesh &r_mesh, bool p_drop_duplicates) {
	std::vector<Face> kept;
	std::set<std::vector<int>> seen;
	for (Face &face : r_mesh.faces) {
		std::vector<std::vector<int>> loops;
		normalize_loop(face.verts, loops);
		for (std::vector<int> &loop : loops) {
			if (p_drop_duplicates) {
				std::vector<int> key = loop;
				std::sort(key.begin(), key.end());
				if (!seen.insert(key).second) {
					continue;
				}
			}
			kept.push_back(Face{ std::move(loop), face.material, face.texture });
		}
	}
	r_mesh.faces = std::move(kept);
}

std::vector<int> compact_faces(PolyMesh &r_mesh, const std::vector<char> &p_remove, const std::vector<int> &p_track) {
	std::vector<int> remap(r_mesh.faces.size(), -1);
	std::vector<Face> kept;
	for (int f = 0; f < int(r_mesh.faces.size()); f++) {
		if (!p_remove[f]) {
			remap[f] = int(kept.size());
			kept.push_back(std::move(r_mesh.faces[f]));
		}
	}
	r_mesh.faces = std::move(kept);
	std::vector<int> tracked;
	for (int f : p_track) {
		if (remap[f] >= 0) {
			tracked.push_back(remap[f]);
		}
	}
	return tracked;
}

std::vector<int> dissolve_groups(PolyMesh &r_mesh, const std::vector<std::vector<int>> &p_groups, const std::unordered_set<int> &p_drop) {
	std::vector<char> remove(r_mesh.faces.size(), 0);
	std::vector<int> result;
	for (const std::vector<int> &group : p_groups) {
		if (group.empty()) {
			continue;
		}
		const std::vector<BoundaryEdge> boundary = region_boundary(r_mesh, group);
		std::unordered_map<int, int> next_of;
		bool simple = !boundary.empty();
		for (const BoundaryEdge &edge : boundary) {
			if (!next_of.emplace(edge.a, edge.b).second) {
				simple = false;
			}
		}
		std::vector<int> loop;
		if (simple) {
			int v = boundary[0].a;
			do {
				loop.push_back(v);
				auto it = next_of.find(v);
				if (it == next_of.end()) {
					simple = false;
					break;
				}
				v = it->second;
			} while (v != boundary[0].a && loop.size() <= boundary.size());
			simple = simple && loop.size() == boundary.size();
		}
		if (simple) {
			std::vector<int> outline;
			for (int v : loop) {
				if (!p_drop.count(v)) {
					outline.push_back(v);
				}
			}
			simple = outline.size() >= 3;
			loop = std::move(outline);
		}
		if (!simple) {
			continue;
		}
		r_mesh.faces[group[0]].verts = std::move(loop);
		for (size_t i = 1; i < group.size(); i++) {
			remove[group[i]] = 1;
		}
		result.push_back(group[0]);
	}
	result = compact_faces(r_mesh, remove, result);
	r_mesh.remove_unused_vertices();
	return result;
}

std::vector<std::vector<int>> groups_from_sets(DisjointSet &r_sets, int p_count, const std::vector<char> &p_member) {
	std::map<int, std::vector<int>> by_root;
	for (int f = 0; f < p_count; f++) {
		if (p_member[f]) {
			by_root[r_sets.find(f)].push_back(f);
		}
	}
	std::vector<std::vector<int>> groups;
	for (auto &entry : by_root) {
		groups.push_back(std::move(entry.second));
	}
	return groups;
}

void drop_two_valence(PolyMesh &r_mesh, const std::unordered_set<int> &p_candidates, real_t p_min_cos_straight) {
	const EdgeMap edge_map(r_mesh);
	std::unordered_map<int, std::vector<int>> neighbours;
	for (const Edge &edge : edge_map.edges) {
		neighbours[edge.a].push_back(edge.b);
		neighbours[edge.b].push_back(edge.a);
	}
	std::unordered_set<int> drop;
	for (int v : p_candidates) {
		auto it = neighbours.find(v);
		if (it == neighbours.end() || it->second.size() != 2) {
			continue;
		}
		const Vector3 d1 = (r_mesh.verts[it->second[0]] - r_mesh.verts[v]).normalized();
		const Vector3 d2 = (r_mesh.verts[it->second[1]] - r_mesh.verts[v]).normalized();
		if (-d1.dot(d2) >= p_min_cos_straight) {
			drop.insert(v);
		}
	}
	if (drop.empty()) {
		return;
	}
	for (Face &face : r_mesh.faces) {
		std::vector<int> loop;
		for (int v : face.verts) {
			if (!drop.count(v)) {
				loop.push_back(v);
			}
		}
		if (loop.size() >= 3) {
			face.verts = std::move(loop);
		}
	}
	r_mesh.remove_unused_vertices();
}

} // namespace

std::vector<int> dissolve_faces(PolyMesh &r_mesh, const std::vector<int> &p_faces) {
	const std::vector<int> faces = unique_valid_faces(r_mesh, p_faces);
	if (faces.empty()) {
		return {};
	}
	std::vector<char> member(r_mesh.faces.size(), 0);
	for (int f : faces) {
		member[f] = 1;
	}
	DisjointSet sets(int(r_mesh.faces.size()));
	for (const Edge &edge : EdgeMap(r_mesh).edges) {
		for (size_t i = 1; i < edge.faces.size(); i++) {
			if (member[edge.faces[0]] && member[edge.faces[i]]) {
				sets.unite(edge.faces[0], edge.faces[i]);
			}
		}
	}
	return dissolve_groups(r_mesh, groups_from_sets(sets, int(r_mesh.faces.size()), member), {});
}

std::vector<int> dissolve_edges(PolyMesh &r_mesh, const std::vector<EdgeRef> &p_edges) {
	const EdgeMap edge_map(r_mesh);
	std::vector<char> member(r_mesh.faces.size(), 0);
	DisjointSet sets(int(r_mesh.faces.size()));
	std::unordered_set<int> endpoints;
	for (const EdgeRef &ref : p_edges) {
		const int e = edge_map.find(ref.a, ref.b);
		if (e < 0 || edge_map.edges[e].faces.size() != 2) {
			continue;
		}
		const Edge &edge = edge_map.edges[e];
		if (r_mesh.face_has_directed_edge(edge.faces[0], ref.a, ref.b) == r_mesh.face_has_directed_edge(edge.faces[1], ref.a, ref.b)) {
			continue; // inconsistent winding: merging would fold the outline
		}
		sets.unite(edge.faces[0], edge.faces[1]);
		member[edge.faces[0]] = 1;
		member[edge.faces[1]] = 1;
		endpoints.insert(ref.a);
		endpoints.insert(ref.b);
	}
	(void)endpoints;
	const std::vector<int> result = dissolve_groups(r_mesh, groups_from_sets(sets, int(r_mesh.faces.size()), member), {});
	// dissolve_groups renumbered the vertices.
	std::unordered_set<int> candidates;
	for (int f : result) {
		candidates.insert(r_mesh.faces[f].verts.begin(), r_mesh.faces[f].verts.end());
	}
	drop_two_valence(r_mesh, candidates, 0.0f);
	return result;
}

std::vector<int> dissolve_vertices(PolyMesh &r_mesh, const std::vector<int> &p_verts) {
	std::unordered_set<int> drop;
	for (int v : p_verts) {
		if (v >= 0 && v < int(r_mesh.verts.size())) {
			drop.insert(v);
		}
	}
	if (drop.empty()) {
		return {};
	}
	std::vector<char> member(r_mesh.faces.size(), 0);
	DisjointSet sets(int(r_mesh.faces.size()));
	std::unordered_map<int, int> first_face;
	for (int f = 0; f < int(r_mesh.faces.size()); f++) {
		for (int v : r_mesh.faces[f].verts) {
			if (!drop.count(v)) {
				continue;
			}
			member[f] = 1;
			auto it = first_face.find(v);
			if (it == first_face.end()) {
				first_face.emplace(v, f);
			} else {
				sets.unite(it->second, f);
			}
		}
	}
	return dissolve_groups(r_mesh, groups_from_sets(sets, int(r_mesh.faces.size()), member), drop);
}

std::vector<int> limited_dissolve(PolyMesh &r_mesh, const std::vector<int> &p_faces, real_t p_max_angle_degrees) {
	const real_t min_cos = std::cos(std::clamp<real_t>(p_max_angle_degrees, 0, 180) * real_t(3.14159265358979323846 / 180.0));
	std::vector<char> scope(r_mesh.faces.size(), p_faces.empty() ? 1 : 0);
	for (int f : unique_valid_faces(r_mesh, p_faces)) {
		scope[f] = 1;
	}
	std::vector<Vector3> normals(r_mesh.faces.size());
	for (int f = 0; f < int(r_mesh.faces.size()); f++) {
		normals[f] = r_mesh.face_normal(f);
	}
	std::vector<char> member(r_mesh.faces.size(), 0);
	DisjointSet sets(int(r_mesh.faces.size()));
	for (const Edge &edge : EdgeMap(r_mesh).edges) {
		if (edge.faces.size() != 2 || !scope[edge.faces[0]] || !scope[edge.faces[1]]) {
			continue;
		}
		if (normals[edge.faces[0]].dot(normals[edge.faces[1]]) < min_cos) {
			continue;
		}
		if (r_mesh.face_has_directed_edge(edge.faces[0], edge.a, edge.b) == r_mesh.face_has_directed_edge(edge.faces[1], edge.a, edge.b)) {
			continue;
		}
		const Face &first = r_mesh.faces[edge.faces[0]];
		const Face &second = r_mesh.faces[edge.faces[1]];
		if (first.material != second.material || !(first.texture == second.texture)) {
			continue;
		}
		sets.unite(edge.faces[0], edge.faces[1]);
		member[edge.faces[0]] = 1;
		member[edge.faces[1]] = 1;
	}
	std::vector<int> result = dissolve_groups(r_mesh, groups_from_sets(sets, int(r_mesh.faces.size()), member), {});

	std::unordered_set<int> candidates;
	if (p_faces.empty()) {
		for (int v = 0; v < int(r_mesh.verts.size()); v++) {
			candidates.insert(v);
		}
	} else {
		// The face indices changed.
		for (int f : result) {
			candidates.insert(r_mesh.faces[f].verts.begin(), r_mesh.faces[f].verts.end());
		}
	}
	drop_two_valence(r_mesh, candidates, min_cos);
	return result;
}

namespace {

Vector3 fit_plane_normal(const std::vector<Vector3> &p_points, const Vector3 &p_center) {
	Vector3 u;
	real_t best = -1;
	for (const Vector3 &p : p_points) {
		const real_t d = p.distance_squared_to(p_center);
		if (d > best) {
			best = d;
			u = p - p_center;
		}
	}
	if (u.length_squared() < 1e-20) {
		return Vector3(0, 1, 0);
	}
	u.normalize();
	Vector3 w;
	best = -1;
	for (const Vector3 &p : p_points) {
		const Vector3 rel = p - p_center;
		const Vector3 off = rel - u * rel.dot(u);
		const real_t d = off.length_squared();
		if (d > best) {
			best = d;
			w = off;
		}
	}
	const Vector3 n = u.cross(w);
	return n.length_squared() > 1e-20 ? n.normalized() : (std::abs(u.y) < 0.9 ? u.cross(Vector3(0, 1, 0)) : u.cross(Vector3(1, 0, 0))).normalized();
}

} // namespace

namespace {

struct Chain {
	std::vector<int> verts;
	bool closed = false;
	int face = -1;
};

bool build_chains(const std::vector<BoundaryEdge> &p_edges, std::vector<Chain> &r_chains) {
	std::map<int, BoundaryEdge> next_of;
	std::unordered_set<int> ends;
	for (const BoundaryEdge &edge : p_edges) {
		if (!next_of.emplace(edge.a, edge).second || !ends.insert(edge.b).second) {
			return false;
		}
	}
	while (!next_of.empty()) {
		auto start = std::find_if(next_of.begin(), next_of.end(), [&](const auto &p_entry) { return !ends.count(p_entry.first); });
		Chain chain;
		chain.closed = start == next_of.end();
		if (chain.closed) {
			start = next_of.begin();
		}
		chain.face = start->second.face;
		chain.verts.push_back(start->first);
		for (auto edge = start; edge != next_of.end(); edge = next_of.find(chain.verts.back())) {
			chain.verts.push_back(edge->second.b);
			next_of.erase(edge);
		}
		if (chain.closed) {
			chain.verts.pop_back();
		}
		r_chains.push_back(std::move(chain));
	}
	return true;
}

std::vector<int> bridge_boundary(PolyMesh &r_mesh, const std::vector<BoundaryEdge> &p_edges) {
	std::vector<Chain> chains;
	if (!build_chains(p_edges, chains) || chains.size() != 2 || chains[0].closed != chains[1].closed) {
		return {};
	}
	const bool closed = chains[0].closed;
	std::vector<int> &first = chains[0].verts;
	std::vector<int> &second = chains[1].verts;
	std::reverse(second.begin(), second.end());
	const int first_count = int(first.size());
	const int second_count = int(second.size());
	auto distance = [&](int p_shift) {
		real_t sum = 0;
		for (int i = 0; i < first_count; i++) {
			const int other = closed ? int(int64_t(i) * second_count / first_count) + p_shift : int(int64_t(i) * (second_count - 1) / (first_count - 1));
			sum += r_mesh.verts[first[i]].distance_squared_to(r_mesh.verts[second[other % second_count]]);
		}
		return sum;
	};
	if (closed) {
		int best = 0;
		real_t shortest = distance(0);
		for (int shift = 1; shift < second_count; shift++) {
			const real_t length = distance(shift);
			if (length < shortest) {
				shortest = length;
				best = shift;
			}
		}
		std::rotate(second.begin(), second.begin() + best, second.end());
	} else {
		const real_t straight = distance(0);
		std::reverse(second.begin(), second.end());
		if (straight <= distance(0)) {
			std::reverse(second.begin(), second.end());
		}
	}

	const int first_steps = closed ? first_count : first_count - 1;
	const int second_steps = closed ? second_count : second_count - 1;
	std::vector<int> result;
	int i = 0;
	int j = 0;
	while (i < first_steps || j < second_steps) {
		const int64_t first_position = int64_t(i + 1) * second_steps;
		const int64_t second_position = int64_t(j + 1) * first_steps;
		const bool step_first = first_position <= second_position;
		const bool step_second = second_position <= first_position;
		std::vector<int> loop = { first[i % first_count] };
		if (step_first) {
			loop.push_back(first[(i + 1) % first_count]);
		}
		if (step_second) {
			loop.push_back(second[(j + 1) % second_count]);
		}
		loop.push_back(second[j % second_count]);
		result.push_back(r_mesh.add_face(std::move(loop), r_mesh.faces[chains[0].face]));
		i += step_first;
		j += step_second;
	}
	return result;
}

} // namespace

std::vector<int> bridge_edges(PolyMesh &r_mesh, const std::vector<EdgeRef> &p_edges) {
	const EdgeMap edge_map(r_mesh);
	std::vector<BoundaryEdge> boundary;
	std::unordered_set<int> seen;
	for (const EdgeRef &ref : p_edges) {
		const int e = edge_map.find(ref.a, ref.b);
		if (e < 0 || !seen.insert(e).second) {
			continue;
		}
		const Edge &edge = edge_map.edges[e];
		if (edge.faces.size() != 1) {
			return {};
		}
		const bool forward = r_mesh.face_has_directed_edge(edge.faces[0], ref.a, ref.b);
		boundary.push_back({ forward ? ref.b : ref.a, forward ? ref.a : ref.b, edge.faces[0] });
	}
	return bridge_boundary(r_mesh, boundary);
}

std::vector<int> bridge_faces(PolyMesh &r_mesh, const std::vector<int> &p_faces) {
	const std::vector<int> faces = unique_valid_faces(r_mesh, p_faces);
	const std::vector<int> bridge = bridge_boundary(r_mesh, region_boundary(r_mesh, faces));
	if (bridge.empty()) {
		return {};
	}
	std::vector<char> remove(r_mesh.faces.size(), 0);
	for (int f : faces) {
		remove[f] = 1;
	}
	const std::vector<int> result = compact_faces(r_mesh, remove, bridge);
	r_mesh.remove_unused_vertices();
	return result;
}

int fill_vertices(PolyMesh &r_mesh, const std::vector<int> &p_verts, const Vector3 &p_facing) {
	std::vector<int> verts;
	std::unordered_set<int> seen;
	for (int v : p_verts) {
		if (v >= 0 && v < int(r_mesh.verts.size()) && seen.insert(v).second) {
			verts.push_back(v);
		}
	}
	const int n = int(verts.size());
	if (n < 3) {
		return -1;
	}
	const EdgeMap edge_map(r_mesh);

	std::vector<int> loop;
	{
		std::unordered_map<int, std::vector<int>> adjacent;
		for (int v : verts) {
			adjacent[v];
		}
		for (const Edge &edge : edge_map.edges) {
			if (seen.count(edge.a) && seen.count(edge.b)) {
				adjacent[edge.a].push_back(edge.b);
				adjacent[edge.b].push_back(edge.a);
			}
		}
		bool cycle = true;
		for (const auto &entry : adjacent) {
			cycle = cycle && entry.second.size() == 2;
		}
		if (cycle) {
			int prev = -1;
			int v = verts[0];
			while (int(loop.size()) < n) {
				loop.push_back(v);
				const std::vector<int> &next = adjacent[v];
				const int step = next[0] == prev ? next[1] : next[0];
				prev = v;
				v = step;
				if (v == verts[0]) {
					break;
				}
			}
			if (int(loop.size()) != n) {
				loop.clear();
			}
		}
	}
	if (loop.empty() && n == 4) {
		std::vector<EdgeRef> found;
		for (const Edge &edge : edge_map.edges) {
			if (seen.count(edge.a) && seen.count(edge.b)) {
				found.push_back({ edge.a, edge.b });
			}
		}
		if (found.size() == 2 && found[0].a != found[1].a && found[0].a != found[1].b && found[0].b != found[1].a && found[0].b != found[1].b) {
			const Vector3 &a = r_mesh.verts[found[0].a];
			const Vector3 &b = r_mesh.verts[found[0].b];
			const Vector3 &c = r_mesh.verts[found[1].a];
			const Vector3 &d = r_mesh.verts[found[1].b];
			if (a.distance_to(c) + b.distance_to(d) <= a.distance_to(d) + b.distance_to(c)) {
				loop = { found[0].a, found[0].b, found[1].b, found[1].a };
			} else {
				loop = { found[0].a, found[0].b, found[1].a, found[1].b };
			}
		}
	}
	if (loop.empty()) {
		std::vector<Vector3> points;
		Vector3 center;
		for (int v : verts) {
			points.push_back(r_mesh.verts[v]);
			center += r_mesh.verts[v];
		}
		center /= real_t(n);
		const Vector3 normal = fit_plane_normal(points, center);
		Vector3 u = std::abs(normal.x) < 0.9 ? Vector3(1, 0, 0).cross(normal) : Vector3(0, 1, 0).cross(normal);
		u.normalize();
		const Vector3 w = normal.cross(u);
		std::vector<std::pair<real_t, int>> order;
		for (int v : verts) {
			const Vector3 rel = r_mesh.verts[v] - center;
			order.push_back({ std::atan2(rel.dot(w), rel.dot(u)), v });
		}
		std::sort(order.begin(), order.end());
		for (const auto &entry : order) {
			loop.push_back(entry.second);
		}
	}

	{
		std::vector<int> key = loop;
		std::sort(key.begin(), key.end());
		for (const Face &face : r_mesh.faces) {
			if (face.verts.size() != key.size()) {
				continue;
			}
			std::vector<int> other = face.verts;
			std::sort(other.begin(), other.end());
			if (other == key) {
				return -1;
			}
		}
	}

	int keep = 0;
	int reverse = 0;
	int material = -1;
	for (int i = 0; i < n; i++) {
		const int a = loop[i];
		const int b = loop[(i + 1) % n];
		const int e = edge_map.find(a, b);
		if (e < 0) {
			continue;
		}
		for (int f : edge_map.edges[e].faces) {
			if (material < 0) {
				material = r_mesh.faces[f].material;
			}
			if (r_mesh.face_has_directed_edge(f, a, b)) {
				reverse++;
			} else {
				keep++;
			}
		}
	}
	bool flip = reverse > keep;
	if (keep == 0 && reverse == 0 && p_facing.length_squared() > 1e-12) {
		Vector3 normal;
		for (int i = 0; i < n; i++) {
			const Vector3 &c = r_mesh.verts[loop[i]];
			const Vector3 &d = r_mesh.verts[loop[(i + 1) % n]];
			normal.x += (c.y - d.y) * (c.z + d.z);
			normal.y += (c.z - d.z) * (c.x + d.x);
			normal.z += (c.x - d.x) * (c.y + d.y);
		}
		flip = normal.dot(p_facing) < 0;
	}
	if (flip) {
		std::reverse(loop.begin(), loop.end());
	}
	return r_mesh.add_face(std::move(loop), std::max(material, 0));
}

namespace {

std::vector<int> apply_vertex_merge(PolyMesh &r_mesh, const std::vector<int> &p_remap) {
	for (Face &face : r_mesh.faces) {
		for (int &v : face.verts) {
			v = p_remap[v];
		}
	}
	normalize_faces(r_mesh, true);
	std::vector<Vector3> kept;
	std::vector<int> compact(r_mesh.verts.size(), -1);
	for (int v = 0; v < int(r_mesh.verts.size()); v++) {
		if (p_remap[v] == v) {
			compact[v] = int(kept.size());
			kept.push_back(r_mesh.verts[v]);
		}
	}
	for (Face &face : r_mesh.faces) {
		for (int &v : face.verts) {
			v = compact[v];
		}
	}
	r_mesh.verts = std::move(kept);
	return compact;
}

} // namespace

int merge_vertices(PolyMesh &r_mesh, const std::vector<int> &p_verts, MergeMode p_mode) {
	std::vector<int> verts;
	std::unordered_set<int> seen;
	for (int v : p_verts) {
		if (v >= 0 && v < int(r_mesh.verts.size()) && seen.insert(v).second) {
			verts.push_back(v);
		}
	}
	if (verts.size() < 2) {
		return 0;
	}
	std::vector<int> remap(r_mesh.verts.size());
	std::iota(remap.begin(), remap.end(), 0);

	if (p_mode == MergeMode::COLLAPSE) {
		DisjointSet sets(int(r_mesh.verts.size()));
		for (const Edge &edge : EdgeMap(r_mesh).edges) {
			if (seen.count(edge.a) && seen.count(edge.b)) {
				sets.unite(edge.a, edge.b);
			}
		}
		std::unordered_map<int, std::vector<int>> groups;
		for (int v : verts) {
			groups[sets.find(v)].push_back(v);
		}
		for (auto &entry : groups) {
			const std::vector<int> &group = entry.second;
			Vector3 center;
			for (int v : group) {
				center += r_mesh.verts[v];
			}
			r_mesh.verts[group[0]] = center / real_t(group.size());
			for (int v : group) {
				remap[v] = group[0];
			}
		}
	} else {
		Vector3 target;
		switch (p_mode) {
			case MergeMode::FIRST:
				target = r_mesh.verts[verts.front()];
				break;
			case MergeMode::LAST:
				target = r_mesh.verts[verts.back()];
				break;
			default:
				for (int v : verts) {
					target += r_mesh.verts[v];
				}
				target /= real_t(verts.size());
				break;
		}
		r_mesh.verts[verts[0]] = target;
		for (int v : verts) {
			remap[v] = verts[0];
		}
	}
	const int before = int(r_mesh.verts.size());
	apply_vertex_merge(r_mesh, remap);
	return before - int(r_mesh.verts.size());
}

int merge_by_distance(PolyMesh &r_mesh, const std::vector<int> &p_verts, real_t p_distance) {
	const real_t distance = std::max<real_t>(p_distance, 0);
	std::vector<int> verts;
	if (p_verts.empty()) {
		verts.resize(r_mesh.verts.size());
		std::iota(verts.begin(), verts.end(), 0);
	} else {
		std::unordered_set<int> seen;
		for (int v : p_verts) {
			if (v >= 0 && v < int(r_mesh.verts.size()) && seen.insert(v).second) {
				verts.push_back(v);
			}
		}
	}
	if (verts.size() < 2) {
		return 0;
	}
	const real_t cell = std::max<real_t>(distance, 1e-6f);
	auto cell_key = [&](const Vector3 &p) {
		const int64_t x = int64_t(std::floor(p.x / cell));
		const int64_t y = int64_t(std::floor(p.y / cell));
		const int64_t z = int64_t(std::floor(p.z / cell));
		return (x * 73856093) ^ (y * 19349663) ^ (z * 83492791);
	};
	std::unordered_map<int64_t, std::vector<int>> grid;
	for (int v : verts) {
		grid[cell_key(r_mesh.verts[v])].push_back(v);
	}
	DisjointSet sets(int(r_mesh.verts.size()));
	const real_t limit_sq = distance * distance;
	for (int v : verts) {
		const Vector3 &p = r_mesh.verts[v];
		for (int dx = -1; dx <= 1; dx++) {
			for (int dy = -1; dy <= 1; dy++) {
				for (int dz = -1; dz <= 1; dz++) {
					auto it = grid.find(cell_key(p + Vector3(dx, dy, dz) * cell));
					if (it == grid.end()) {
						continue;
					}
					for (int other : it->second) {
						if (other > v && p.distance_squared_to(r_mesh.verts[other]) <= limit_sq) {
							sets.unite(v, other);
						}
					}
				}
			}
		}
	}
	std::vector<int> remap(r_mesh.verts.size());
	std::iota(remap.begin(), remap.end(), 0);
	std::unordered_map<int, int> survivor;
	int merged = 0;
	for (int v : verts) {
		const int root = sets.find(v);
		auto it = survivor.find(root);
		if (it == survivor.end()) {
			survivor.emplace(root, v);
		} else {
			remap[v] = it->second;
			merged++;
		}
	}
	if (merged == 0) {
		return 0;
	}
	apply_vertex_merge(r_mesh, remap);
	return merged;
}

int merge_onto_others(PolyMesh &r_mesh, std::vector<int> &r_verts, real_t p_distance) {
	const real_t distance = std::max<real_t>(p_distance, 1e-5f);
	std::vector<char> moved(r_mesh.verts.size(), 0);
	for (int v : r_verts) {
		moved[v] = 1;
	}
	auto cell_key = [&](const Vector3 &p_position) {
		return std::array<int64_t, 3>{ int64_t(std::floor(p_position.x / distance)), int64_t(std::floor(p_position.y / distance)), int64_t(std::floor(p_position.z / distance)) };
	};
	std::map<std::array<int64_t, 3>, std::vector<int>> grid;
	for (int v : r_verts) {
		grid[cell_key(r_mesh.verts[v])].push_back(v);
	}
	std::vector<int> remap(r_mesh.verts.size());
	std::iota(remap.begin(), remap.end(), 0);
	std::vector<real_t> nearest(r_mesh.verts.size(), std::nextafter(distance * distance, std::numeric_limits<real_t>::max()));
	for (int other = 0; other < int(r_mesh.verts.size()); other++) {
		if (moved[other]) {
			continue;
		}
		const std::array<int64_t, 3> cell = cell_key(r_mesh.verts[other]);
		for (int64_t x = cell[0] - 1; x <= cell[0] + 1; x++) {
			for (int64_t y = cell[1] - 1; y <= cell[1] + 1; y++) {
				for (int64_t z = cell[2] - 1; z <= cell[2] + 1; z++) {
					const auto found = grid.find({ x, y, z });
					if (found == grid.end()) {
						continue;
					}
					for (int v : found->second) {
						const real_t length = r_mesh.verts[v].distance_squared_to(r_mesh.verts[other]);
						if (length < nearest[v]) {
							nearest[v] = length;
							remap[v] = other;
						}
					}
				}
			}
		}
	}
	const int before = int(r_mesh.verts.size());
	const std::vector<int> compact = apply_vertex_merge(r_mesh, remap);
	for (int &v : r_verts) {
		v = compact[remap[v]];
	}
	return before - int(r_mesh.verts.size());
}

void split_faces(PolyMesh &r_mesh, const std::vector<int> &p_faces) {
	const std::vector<int> faces = unique_valid_faces(r_mesh, p_faces);
	if (faces.empty()) {
		return;
	}
	std::vector<char> member(r_mesh.faces.size(), 0);
	for (int f : faces) {
		member[f] = 1;
	}
	std::vector<char> used_outside(r_mesh.verts.size(), 0);
	for (int f = 0; f < int(r_mesh.faces.size()); f++) {
		if (!member[f]) {
			for (int v : r_mesh.faces[f].verts) {
				used_outside[v] = 1;
			}
		}
	}
	std::unordered_map<int, int> copy;
	for (int f : faces) {
		for (int &v : r_mesh.faces[f].verts) {
			if (!used_outside[v]) {
				continue;
			}
			auto it = copy.find(v);
			if (it == copy.end()) {
				it = copy.emplace(v, r_mesh.add_vertex(r_mesh.verts[v])).first;
			}
			v = it->second;
		}
	}
}

std::vector<int> duplicate_faces(PolyMesh &r_mesh, const std::vector<int> &p_faces, const std::vector<int> &p_loose_verts, std::vector<int> *r_new_verts) {
	const std::vector<int> faces = unique_valid_faces(r_mesh, p_faces);
	std::unordered_map<int, int> copy;
	std::vector<int> new_verts;
	auto copy_of = [&](int v) {
		auto it = copy.find(v);
		if (it == copy.end()) {
			it = copy.emplace(v, r_mesh.add_vertex(r_mesh.verts[v])).first;
			new_verts.push_back(it->second);
		}
		return it->second;
	};
	std::vector<int> result;
	for (int f : faces) {
		std::vector<int> loop;
		for (int v : r_mesh.faces[f].verts) {
			loop.push_back(copy_of(v));
		}
		result.push_back(r_mesh.add_face(std::move(loop), r_mesh.faces[f]));
	}
	for (int v : p_loose_verts) {
		if (v >= 0 && v < int(r_mesh.verts.size()) && !copy.count(v)) {
			copy_of(v);
		}
	}
	if (r_new_verts) {
		*r_new_verts = std::move(new_verts);
	}
	return result;
}

std::vector<EdgeRef> boundary_edges(const PolyMesh &p_mesh, const std::vector<int> &p_faces) {
	std::vector<int> faces = unique_valid_faces(p_mesh, p_faces);
	if (faces.empty()) {
		faces.resize(p_mesh.faces.size());
		std::iota(faces.begin(), faces.end(), 0);
	}
	std::vector<EdgeRef> out;
	for (const BoundaryEdge &edge : region_boundary(p_mesh, faces)) {
		out.push_back({ edge.a, edge.b });
	}
	return out;
}

std::vector<EdgeRef> non_manifold_edges(const PolyMesh &p_mesh) {
	std::vector<EdgeRef> out;
	for (const Edge &edge : EdgeMap(p_mesh).edges) {
		if (edge.faces.size() != 2) {
			out.push_back({ edge.a, edge.b });
		}
	}
	return out;
}

} // namespace em::ops
