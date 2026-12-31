#include "primitives.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <set>

namespace em::primitives {

namespace {

constexpr double PI = 3.14159265358979323846;
constexpr double TAU = 2.0 * PI;

struct CubeSide {
	int axis;
	int side;
	int t1;
	int t2;
};

const CubeSide CUBE_SIDES[6] = {
	{ 0, 1, 1, 2 },
	{ 0, 0, 2, 1 },
	{ 1, 1, 2, 0 },
	{ 1, 0, 0, 2 },
	{ 2, 1, 0, 1 },
	{ 2, 0, 1, 0 },
};

PolyMesh extrude_outline(const std::vector<Vector2> &p_points, const std::vector<std::vector<int>> &p_faces, real_t p_depth) {
	PolyMesh mesh;
	const int count = int(p_points.size());
	for (const real_t depth : { p_depth * 0.5f, -p_depth * 0.5f }) {
		for (const Vector2 &point : p_points) {
			mesh.add_vertex(Vector3(point.x, point.y, depth));
		}
	}
	std::set<std::pair<int, int>> edges;
	for (const std::vector<int> &face : p_faces) {
		for (size_t i = 0; i < face.size(); i++) {
			edges.insert({ face[i], face[(i + 1) % face.size()] });
		}
	}
	for (const std::vector<int> &face : p_faces) {
		mesh.add_face(face);
		std::vector<int> back(face.rbegin(), face.rend());
		for (int &vertex : back) {
			vertex += count;
		}
		mesh.add_face(std::move(back));
	}
	for (const auto &edge : edges) {
		if (!edges.count({ edge.second, edge.first })) {
			mesh.add_face({ edge.second, edge.first, edge.first + count, edge.second + count });
		}
	}
	return mesh;
}

void turn_to_side(PolyMesh &r_mesh) {
	for (Vector3 &vertex : r_mesh.verts) {
		vertex = Vector3(vertex.z, vertex.y, -vertex.x);
	}
}

PolyMesh frame(const Vector3 &p_size, const std::vector<Vector2> &p_opening) {
	const real_t half_width = p_size.x * 0.5f;
	const real_t top = p_size.y * 0.5f;
	const real_t left = p_opening.front().x;
	const real_t right = p_opening.back().x;
	const real_t spring = p_opening.front().y;

	std::vector<Vector2> points = {
		Vector2(-half_width, -top), Vector2(left, -top), Vector2(-half_width, spring), Vector2(-half_width, top),
		Vector2(half_width, -top), Vector2(right, -top), Vector2(half_width, spring), Vector2(half_width, top)
	};
	const int first = int(points.size());
	for (const Vector2 &point : p_opening) {
		points.push_back(point);
		points.push_back(Vector2(point.x, top));
	}
	const int last = int(points.size()) - 2;
	std::vector<std::vector<int>> faces = {
		{ 0, 1, first, 2 },
		{ 2, first, first + 1, 3 },
		{ 5, 4, 6, last },
		{ last, 6, 7, last + 1 },
	};
	for (int i = first; i < last; i += 2) {
		faces.push_back({ i, i + 2, i + 3, i + 1 });
	}
	return extrude_outline(points, faces, p_size.z);
}

} // namespace

PolyMesh cube(const Vector3 &p_size, int p_subdivisions) {
	const int s = std::max(1, p_subdivisions + 1);
	PolyMesh mesh;
	std::map<std::array<int, 3>, int> lattice;

	auto vertex_at = [&](int i, int j, int k) {
		const std::array<int, 3> key = { i, j, k };
		auto it = lattice.find(key);
		if (it != lattice.end()) {
			return it->second;
		}
		const Vector3 pos(
				(real_t(i) / s - 0.5f) * p_size.x,
				(real_t(j) / s - 0.5f) * p_size.y,
				(real_t(k) / s - 0.5f) * p_size.z);
		const int id = mesh.add_vertex(pos);
		lattice.emplace(key, id);
		return id;
	};

	for (const CubeSide &side : CUBE_SIDES) {
		for (int b = 0; b < s; b++) {
			for (int a = 0; a < s; a++) {
				std::vector<int> loop;
				const int corners[4][2] = { { a, b }, { a + 1, b }, { a + 1, b + 1 }, { a, b + 1 } };
				for (const auto &corner : corners) {
					std::array<int, 3> c = { 0, 0, 0 };
					c[side.axis] = side.side * s;
					c[side.t1] = corner[0];
					c[side.t2] = corner[1];
					loop.push_back(vertex_at(c[0], c[1], c[2]));
				}
				mesh.add_face(std::move(loop));
			}
		}
	}
	return mesh;
}

PolyMesh plane(const Vector3 &p_size, int p_subdivisions) {
	const int s = std::max(1, p_subdivisions + 1);
	PolyMesh mesh;
	for (int iz = 0; iz <= s; iz++) {
		for (int ix = 0; ix <= s; ix++) {
			mesh.add_vertex(Vector3((real_t(ix) / s - 0.5f) * p_size.x, 0, (real_t(iz) / s - 0.5f) * p_size.z));
		}
	}
	auto id = [s](int iz, int ix) { return iz * (s + 1) + ix; };
	for (int iz = 0; iz < s; iz++) {
		for (int ix = 0; ix < s; ix++) {
			mesh.add_face({ id(iz, ix), id(iz, ix + 1), id(iz + 1, ix + 1), id(iz + 1, ix) });
		}
	}
	for (Face &face : mesh.faces) {
		std::reverse(face.verts.begin(), face.verts.end());
	}
	return mesh;
}

PolyMesh cylinder(real_t p_radius, real_t p_height, int p_segments, bool p_caps) {
	const int n = std::max(3, p_segments);
	PolyMesh mesh;
	const real_t half = p_height * 0.5f;
	for (int i = 0; i < n; i++) {
		const real_t angle = real_t(TAU) * i / n;
		const real_t x = std::cos(angle) * p_radius;
		const real_t z = -std::sin(angle) * p_radius;
		mesh.add_vertex(Vector3(x, -half, z));
		mesh.add_vertex(Vector3(x, half, z));
	}
	auto bottom = [n](int i) { return (i % n) * 2; };
	auto top = [n](int i) { return (i % n) * 2 + 1; };
	for (int i = 0; i < n; i++) {
		mesh.add_face({ bottom(i), bottom(i + 1), top(i + 1), top(i) });
	}
	if (p_caps) {
		std::vector<int> top_loop;
		std::vector<int> bottom_loop;
		for (int i = 0; i < n; i++) {
			top_loop.push_back(top(i));
			bottom_loop.push_back(bottom(n - 1 - i));
		}
		mesh.add_face(std::move(top_loop));
		mesh.add_face(std::move(bottom_loop));
	}
	return mesh;
}

PolyMesh uv_sphere(real_t p_radius, int p_rings, int p_segments) {
	const int rings = std::max(2, p_rings);
	const int n = std::max(3, p_segments);
	PolyMesh mesh;

	const int top_pole = mesh.add_vertex(Vector3(0, p_radius, 0));
	for (int j = 1; j < rings; j++) {
		const real_t phi = real_t(PI) * j / rings;
		const real_t y = std::cos(phi) * p_radius;
		const real_t rho = std::sin(phi) * p_radius;
		for (int i = 0; i < n; i++) {
			const real_t angle = real_t(TAU) * i / n;
			mesh.add_vertex(Vector3(std::cos(angle) * rho, y, -std::sin(angle) * rho));
		}
	}
	const int bottom_pole = mesh.add_vertex(Vector3(0, -p_radius, 0));
	auto ring = [n](int j, int i) { return 1 + (j - 1) * n + (i % n); };

	for (int i = 0; i < n; i++) {
		mesh.add_face({ ring(1, i), ring(1, i + 1), top_pole });
	}
	for (int j = 1; j + 1 < rings; j++) {
		for (int i = 0; i < n; i++) {
			mesh.add_face({ ring(j + 1, i), ring(j + 1, i + 1), ring(j, i + 1), ring(j, i) });
		}
	}
	for (int i = 0; i < n; i++) {
		mesh.add_face({ bottom_pole, ring(rings - 1, i + 1), ring(rings - 1, i) });
	}
	return mesh;
}

PolyMesh ramp(const Vector3 &p_size) {
	const Vector2 half(p_size.z * 0.5f, p_size.y * 0.5f);
	PolyMesh mesh = extrude_outline({ Vector2(-half.x, -half.y), Vector2(half.x, -half.y), Vector2(half.x, half.y) }, { { 0, 1, 2 } }, p_size.x);
	turn_to_side(mesh);
	return mesh;
}

PolyMesh stairs(const Vector3 &p_size, int p_steps) {
	const int steps = std::max(1, p_steps);
	const Vector2 half(p_size.z * 0.5f, p_size.y * 0.5f);
	std::vector<Vector2> points = { Vector2(-half.x, -half.y), Vector2(half.x, -half.y) };
	for (int step = steps; step > 0; step--) {
		const real_t height = p_size.y * step / steps - half.y;
		points.push_back(Vector2(p_size.z * step / steps - half.x, height));
		points.push_back(Vector2(p_size.z * (step - 1) / steps - half.x, height));
	}
	std::vector<int> outline;
	for (int i = 0; i < int(points.size()); i++) {
		outline.push_back(i);
	}
	PolyMesh mesh = extrude_outline(points, { outline }, p_size.x);
	turn_to_side(mesh);
	return mesh;
}

PolyMesh arch(const Vector3 &p_size, real_t p_opening_width, real_t p_opening_height, int p_segments) {
	const int segments = std::max(2, p_segments);
	const real_t radius = std::min(p_opening_width, p_size.x * 0.98f) * 0.5f;
	const real_t height = std::min(p_opening_height, p_size.y * 0.98f);
	const real_t rise = std::min(radius, height * 0.9f);
	const real_t spring = height - rise - p_size.y * 0.5f;
	std::vector<Vector2> opening;
	for (int i = 0; i <= segments; i++) {
		const real_t angle = real_t(PI) * i / segments;
		const bool end = i == 0 || i == segments;
		opening.push_back(Vector2(-std::cos(angle) * radius, spring + (end ? 0 : std::sin(angle) * rise)));
	}
	return frame(p_size, opening);
}

PolyMesh door_frame(const Vector3 &p_size, real_t p_opening_width, real_t p_opening_height) {
	const real_t half_width = std::min(p_opening_width, p_size.x * 0.98f) * 0.5f;
	const real_t top = std::min(p_opening_height, p_size.y * 0.98f) - p_size.y * 0.5f;
	return frame(p_size, { Vector2(-half_width, top), Vector2(half_width, top) });
}

} // namespace em::primitives
