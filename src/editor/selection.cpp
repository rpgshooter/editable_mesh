#include "selection.h"

#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/variant/projection.hpp>
#include <godot_cpp/variant/vector4.hpp>

#include <algorithm>
#include <cmath>
#include <limits>

namespace em::editor {

bool Selection::is_empty(SelectMode p_mode) const {
	switch (p_mode) {
		case SelectMode::VERTEX:
			return verts.empty();
		case SelectMode::EDGE:
			return edges.empty();
		case SelectMode::FACE:
			return faces.empty();
		default:
			return true;
	}
}

void Selection::validate(const PolyMesh &p_mesh) {
	const int vert_count = int(p_mesh.verts.size());
	for (auto it = verts.begin(); it != verts.end();) {
		it = (*it < 0 || *it >= vert_count) ? verts.erase(it) : std::next(it);
	}
	const EdgeMap edge_map(p_mesh);
	for (auto it = edges.begin(); it != edges.end();) {
		it = edge_map.index.count(*it) ? std::next(it) : edges.erase(it);
	}
	const int face_count = int(p_mesh.faces.size());
	for (auto it = faces.begin(); it != faces.end();) {
		it = (*it < 0 || *it >= face_count) ? faces.erase(it) : std::next(it);
	}
}

std::vector<int> Selection::affected_vertices(SelectMode p_mode, const PolyMesh &p_mesh) const {
	std::set<int> out;
	switch (p_mode) {
		case SelectMode::VERTEX:
			out = verts;
			break;
		case SelectMode::EDGE:
			for (const ops::EdgeRef &edge : edge_refs()) {
				out.insert(edge.a);
				out.insert(edge.b);
			}
			break;
		case SelectMode::FACE:
			for (int f : faces) {
				out.insert(p_mesh.faces[f].verts.begin(), p_mesh.faces[f].verts.end());
			}
			break;
		default:
			break;
	}
	return std::vector<int>(out.begin(), out.end());
}

std::vector<ops::EdgeRef> Selection::edge_refs() const {
	std::vector<ops::EdgeRef> out;
	out.reserve(edges.size());
	for (uint64_t key : edges) {
		out.push_back({ int(key >> 32), int(key & 0xffffffff) });
	}
	return out;
}

void Selection::set_edges(const std::vector<ops::EdgeRef> &p_edges) {
	edges.clear();
	for (const ops::EdgeRef &edge : p_edges) {
		edges.insert(edge_key(edge.a, edge.b));
	}
}

void Selection::select_all(SelectMode p_mode, const PolyMesh &p_mesh) {
	clear();
	switch (p_mode) {
		case SelectMode::VERTEX:
			for (int v = 0; v < int(p_mesh.verts.size()); v++) {
				verts.insert(v);
			}
			break;
		case SelectMode::EDGE:
			for (const auto &entry : EdgeMap(p_mesh).index) {
				edges.insert(entry.first);
			}
			break;
		case SelectMode::FACE:
			for (int f = 0; f < int(p_mesh.faces.size()); f++) {
				faces.insert(f);
			}
			break;
		default:
			break;
	}
}

std::vector<int> Selection::selected_faces(SelectMode p_mode, const PolyMesh &p_mesh) const {
	std::vector<int> out;
	switch (p_mode) {
		case SelectMode::VERTEX:
			for (int f = 0; f < int(p_mesh.faces.size()); f++) {
				bool all = true;
				for (int v : p_mesh.faces[f].verts) {
					all = all && verts.count(v) > 0;
				}
				if (all) {
					out.push_back(f);
				}
			}
			break;
		case SelectMode::EDGE:
			for (int f = 0; f < int(p_mesh.faces.size()); f++) {
				const std::vector<int> &loop = p_mesh.faces[f].verts;
				bool all = true;
				for (size_t i = 0; i < loop.size() && all; i++) {
					all = edges.count(edge_key(loop[i], loop[(i + 1) % loop.size()])) > 0;
				}
				if (all) {
					out.push_back(f);
				}
			}
			break;
		case SelectMode::FACE:
			out.assign(faces.begin(), faces.end());
			break;
		default:
			break;
	}
	return out;
}

std::vector<ops::EdgeRef> Selection::selected_edges(SelectMode p_mode, const PolyMesh &p_mesh) const {
	std::set<uint64_t> keys;
	switch (p_mode) {
		case SelectMode::VERTEX:
			for (const Edge &edge : EdgeMap(p_mesh).edges) {
				if (verts.count(edge.a) && verts.count(edge.b)) {
					keys.insert(edge_key(edge.a, edge.b));
				}
			}
			break;
		case SelectMode::EDGE:
			keys = edges;
			break;
		case SelectMode::FACE:
			for (int f : faces) {
				const std::vector<int> &loop = p_mesh.faces[f].verts;
				for (size_t i = 0; i < loop.size(); i++) {
					keys.insert(edge_key(loop[i], loop[(i + 1) % loop.size()]));
				}
			}
			break;
		default:
			break;
	}
	std::vector<ops::EdgeRef> out;
	for (uint64_t key : keys) {
		out.push_back({ int(key >> 32), int(key & 0xffffffff) });
	}
	return out;
}

void Selection::set_from_vertices(SelectMode p_mode, const PolyMesh &p_mesh, const std::vector<int> &p_verts) {
	Selection next;
	next.verts.insert(p_verts.begin(), p_verts.end());
	switch (p_mode) {
		case SelectMode::EDGE:
			next.set_edges(next.selected_edges(SelectMode::VERTEX, p_mesh));
			next.verts.clear();
			break;
		case SelectMode::FACE: {
			const std::vector<int> f = next.selected_faces(SelectMode::VERTEX, p_mesh);
			next.verts.clear();
			next.faces.insert(f.begin(), f.end());
			break;
		}
		default:
			break;
	}
	*this = next;
}

void Selection::set_faces(SelectMode p_mode, const PolyMesh &p_mesh, const std::vector<int> &p_faces) {
	clear();
	if (p_mode == SelectMode::FACE) {
		faces.insert(p_faces.begin(), p_faces.end());
		return;
	}
	Selection tmp;
	tmp.faces.insert(p_faces.begin(), p_faces.end());
	if (p_mode == SelectMode::EDGE) {
		set_edges(tmp.selected_edges(SelectMode::FACE, p_mesh));
	} else {
		const std::vector<int> v = tmp.affected_vertices(SelectMode::FACE, p_mesh);
		verts.insert(v.begin(), v.end());
	}
}

void Selection::invert(SelectMode p_mode, const PolyMesh &p_mesh) {
	Selection all;
	all.select_all(p_mode, p_mesh);
	switch (p_mode) {
		case SelectMode::VERTEX:
			for (int v : verts) {
				all.verts.erase(v);
			}
			break;
		case SelectMode::EDGE:
			for (uint64_t key : edges) {
				all.edges.erase(key);
			}
			break;
		case SelectMode::FACE:
			for (int f : faces) {
				all.faces.erase(f);
			}
			break;
		default:
			return;
	}
	*this = all;
}

void Selection::grow(SelectMode p_mode, const PolyMesh &p_mesh) {
	const std::vector<int> seeds = affected_vertices(p_mode, p_mesh);
	std::set<int> touched(seeds.begin(), seeds.end());
	switch (p_mode) {
		case SelectMode::VERTEX:
			for (const Edge &edge : EdgeMap(p_mesh).edges) {
				if (touched.count(edge.a) || touched.count(edge.b)) {
					verts.insert(edge.a);
					verts.insert(edge.b);
				}
			}
			break;
		case SelectMode::EDGE:
			for (const Edge &edge : EdgeMap(p_mesh).edges) {
				if (touched.count(edge.a) || touched.count(edge.b)) {
					edges.insert(edge_key(edge.a, edge.b));
				}
			}
			break;
		case SelectMode::FACE:
			for (int f = 0; f < int(p_mesh.faces.size()); f++) {
				for (int v : p_mesh.faces[f].verts) {
					if (touched.count(v)) {
						faces.insert(f);
						break;
					}
				}
			}
			break;
		default:
			break;
	}
}

void Selection::shrink(SelectMode p_mode, const PolyMesh &p_mesh) {
	const std::vector<int> selected = affected_vertices(p_mode, p_mesh);
	std::set<int> interior(selected.begin(), selected.end());
	switch (p_mode) {
		case SelectMode::VERTEX:
			for (const Edge &edge : EdgeMap(p_mesh).edges) {
				if (!verts.count(edge.a) || !verts.count(edge.b)) {
					interior.erase(edge.a);
					interior.erase(edge.b);
				}
			}
			verts = interior;
			break;
		case SelectMode::EDGE: {
			for (const Edge &edge : EdgeMap(p_mesh).edges) {
				if (!edges.count(edge_key(edge.a, edge.b))) {
					interior.erase(edge.a);
					interior.erase(edge.b);
				}
			}
			std::set<uint64_t> kept;
			for (uint64_t key : edges) {
				if (interior.count(int(key >> 32)) && interior.count(int(key & 0xffffffff))) {
					kept.insert(key);
				}
			}
			edges = kept;
			break;
		}
		case SelectMode::FACE: {
			for (int f = 0; f < int(p_mesh.faces.size()); f++) {
				if (!faces.count(f)) {
					for (int v : p_mesh.faces[f].verts) {
						interior.erase(v);
					}
				}
			}
			std::set<int> kept;
			for (int f : faces) {
				bool all = true;
				for (int v : p_mesh.faces[f].verts) {
					all = all && interior.count(v) > 0;
				}
				if (all) {
					kept.insert(f);
				}
			}
			faces = kept;
			break;
		}
		default:
			break;
	}
}

void Selection::select_linked(SelectMode p_mode, const PolyMesh &p_mesh, const std::vector<int> &p_seed_verts, bool p_extend) {
	std::vector<int> parent(p_mesh.verts.size());
	for (int i = 0; i < int(parent.size()); i++) {
		parent[i] = i;
	}
	auto find = [&](int x) {
		while (parent[x] != x) {
			parent[x] = parent[parent[x]];
			x = parent[x];
		}
		return x;
	};
	for (const Face &face : p_mesh.faces) {
		for (size_t i = 1; i < face.verts.size(); i++) {
			parent[find(face.verts[0])] = find(face.verts[i]);
		}
	}
	const std::vector<int> seeds = p_seed_verts.empty() ? affected_vertices(p_mode, p_mesh) : p_seed_verts;
	std::set<int> roots;
	for (int v : seeds) {
		if (v >= 0 && v < int(parent.size())) {
			roots.insert(find(v));
		}
	}
	std::vector<int> linked;
	for (int v = 0; v < int(parent.size()); v++) {
		if (roots.count(find(v))) {
			linked.push_back(v);
		}
	}
	Selection next;
	next.set_from_vertices(p_mode, p_mesh, linked);
	if (p_extend) {
		verts.insert(next.verts.begin(), next.verts.end());
		edges.insert(next.edges.begin(), next.edges.end());
		faces.insert(next.faces.begin(), next.faces.end());
	} else {
		*this = next;
	}
}

namespace {

struct VertexEdges {
	std::vector<std::vector<int>> of_vertex;
	explicit VertexEdges(const EdgeMap &p_map, size_t p_vert_count) :
			of_vertex(p_vert_count) {
		for (int e = 0; e < int(p_map.edges.size()); e++) {
			of_vertex[p_map.edges[e].a].push_back(e);
			of_vertex[p_map.edges[e].b].push_back(e);
		}
	}
};

bool share_face(const Edge &p_a, const Edge &p_b) {
	for (int f : p_a.faces) {
		for (int g : p_b.faces) {
			if (f == g) {
				return true;
			}
		}
	}
	return false;
}

} // namespace

std::vector<ops::EdgeRef> edge_loop(const PolyMesh &p_mesh, const ops::EdgeRef &p_edge) {
	const EdgeMap edge_map(p_mesh);
	const int start = edge_map.find(p_edge.a, p_edge.b);
	if (start < 0) {
		return {};
	}
	const VertexEdges around(edge_map, p_mesh.verts.size());
	std::set<int> visited = { start };
	std::vector<int> loop = { start };
	const bool boundary_walk = edge_map.edges[start].faces.size() == 1;

	for (int end : { edge_map.edges[start].a, edge_map.edges[start].b }) {
		int edge = start;
		int vertex = end;
		while (true) {
			const Edge &current = edge_map.edges[edge];
			int next = -1;
			if (boundary_walk) {
				int open = 0;
				for (int e : around.of_vertex[vertex]) {
					if (e != edge && edge_map.edges[e].faces.size() == 1) {
						open++;
						next = e;
					}
				}
				if (open != 1) {
					break;
				}
			} else {
				if (around.of_vertex[vertex].size() != 4) {
					break;
				}
				bool manifold = true;
				for (int e : around.of_vertex[vertex]) {
					manifold = manifold && edge_map.edges[e].faces.size() == 2;
					if (e != edge && !share_face(current, edge_map.edges[e])) {
						next = e;
					}
				}
				if (!manifold) {
					break;
				}
			}
			if (next < 0 || !visited.insert(next).second) {
				break;
			}
			loop.push_back(next);
			edge = next;
			vertex = edge_map.edges[next].a == vertex ? edge_map.edges[next].b : edge_map.edges[next].a;
		}
	}
	std::vector<ops::EdgeRef> out;
	for (int e : loop) {
		out.push_back({ edge_map.edges[e].a, edge_map.edges[e].b });
	}
	return out;
}

std::vector<ops::EdgeRef> edge_ring(const PolyMesh &p_mesh, const ops::EdgeRef &p_edge, std::vector<int> *r_faces) {
	const EdgeMap edge_map(p_mesh);
	const int start = edge_map.find(p_edge.a, p_edge.b);
	if (start < 0) {
		return {};
	}
	std::set<uint64_t> visited = { edge_key(p_edge.a, p_edge.b) };
	std::vector<ops::EdgeRef> ring = { p_edge };
	std::set<int> seen_faces;
	std::vector<int> faces;
	for (int face : edge_map.edges[start].faces) {
		ops::EdgeRef edge = p_edge;
		while (seen_faces.insert(face).second) {
			const std::vector<int> &loop = p_mesh.faces[face].verts;
			if (loop.size() != 4) {
				break;
			}
			ops::EdgeRef next = { -1, -1 };
			for (int i = 0; i < 4; i++) {
				if (edge_key(loop[i], loop[(i + 1) % 4]) == edge_key(edge.a, edge.b)) {
					next = { loop[(i + 2) % 4], loop[(i + 3) % 4] };
				}
			}
			if (next.a < 0) {
				break;
			}
			faces.push_back(face);
			if (!visited.insert(edge_key(next.a, next.b)).second) {
				break;
			}
			ring.push_back(next);
			const int e = edge_map.find(next.a, next.b);
			if (edge_map.edges[e].faces.size() != 2) {
				break;
			}
			face = edge_map.edges[e].faces[0] == face ? edge_map.edges[e].faces[1] : edge_map.edges[e].faces[0];
			edge = next;
		}
	}
	if (r_faces) {
		*r_faces = std::move(faces);
	}
	return ring;
}

namespace {

class ScreenFilter {
	Transform3D to_camera;
	Projection projection;
	Vector2 half_size;
	Vector2 mouse;
	real_t reach;
	bool usable = false;

	bool project(const Vector3 &p_world, Vector2 &r_screen) const {
		const Vector3 local = to_camera.xform(p_world);
		const Vector4 clip = projection.xform(Vector4(local.x, local.y, local.z, 1));
		if (std::abs(clip.w) < 1e-6f) {
			return false;
		}
		r_screen = Vector2((clip.x / clip.w + 1) * half_size.x, (1 - clip.y / clip.w) * half_size.y);
		return true;
	}

public:
	ScreenFilter(const Camera3D *p_camera, const Vector2 &p_mouse, real_t p_radius) :
			mouse(p_mouse), reach(p_radius + 2) {
		const Viewport *viewport = p_camera->get_viewport();
		if (!viewport) {
			return;
		}
		to_camera = p_camera->get_camera_transform().affine_inverse();
		projection = p_camera->get_camera_projection();
		half_size = viewport->get_visible_rect().size / 2;
		usable = true;
	}

	bool may_touch(const Vector3 &p_from, const Vector3 &p_to) const {
		Vector2 from;
		Vector2 to;
		if (!usable || !project(p_from, from) || !project(p_to, to)) {
			return true;
		}
		return std::min(from.x, to.x) <= mouse.x + reach && std::max(from.x, to.x) >= mouse.x - reach &&
				std::min(from.y, to.y) <= mouse.y + reach && std::max(from.y, to.y) >= mouse.y - reach;
	}
};

} // namespace

void Picker::rebuild(const PolyMesh &p_mesh, const Transform3D &p_to_world) {
	mesh = &p_mesh;
	edge_table.update(p_mesh);
	world_verts.resize(p_mesh.verts.size());
	for (size_t i = 0; i < p_mesh.verts.size(); i++) {
		world_verts[i] = p_to_world.xform(p_mesh.verts[i]);
	}
	tris.clear();
	tri_face.clear();
	std::vector<int> local;
	for (int f = 0; f < int(p_mesh.faces.size()); f++) {
		local.clear();
		p_mesh.triangulate_face(f, local);
		for (size_t i = 0; i + 2 < local.size(); i += 3) {
			tris.push_back(world_verts[local[i]]);
			tris.push_back(world_verts[local[i + 1]]);
			tris.push_back(world_verts[local[i + 2]]);
			tri_face.push_back(f);
		}
	}
}

bool Picker::ray_hit(const Vector3 &p_origin, const Vector3 &p_dir, real_t p_max_t, int *r_face, real_t *r_t) const {
	bool hit = false;
	real_t best = p_max_t;
	for (size_t i = 0; i < tri_face.size(); i++) {
		const Vector3 &a = tris[i * 3];
		const Vector3 e1 = tris[i * 3 + 1] - a;
		const Vector3 e2 = tris[i * 3 + 2] - a;
		const Vector3 p = p_dir.cross(e2);
		const real_t det = e1.dot(p);
		if (std::abs(det) < 1e-12) {
			continue;
		}
		const real_t inv = 1.0f / det;
		const Vector3 s = p_origin - a;
		const real_t u = s.dot(p) * inv;
		if (u < 0 || u > 1) {
			continue;
		}
		const Vector3 q = s.cross(e1);
		const real_t v = p_dir.dot(q) * inv;
		if (v < 0 || u + v > 1) {
			continue;
		}
		const real_t t = e2.dot(q) * inv;
		if (t > 1e-6f && t < best) {
			best = t;
			hit = true;
			if (r_face) {
				*r_face = tri_face[i];
			}
		}
	}
	if (hit && r_t) {
		*r_t = best;
	}
	return hit;
}

bool Picker::is_occluded(const Camera3D *p_camera, const Vector3 &p_point) const {
	const Vector3 origin = p_camera->project_ray_origin(p_camera->unproject_position(p_point));
	Vector3 dir = p_point - origin;
	const real_t dist = dir.length();
	if (dist < 1e-6f) {
		return false;
	}
	dir /= dist;
	const real_t margin = std::max<real_t>(dist * 1e-3f, 1e-4f);
	return ray_hit(origin, dir, dist - margin, nullptr, nullptr);
}

int Picker::pick_vertex(const Camera3D *p_camera, const Vector2 &p_mouse, real_t p_radius, bool p_xray, const std::vector<char> *p_ignored) const {
	std::vector<std::pair<real_t, int>> candidates;
	const ScreenFilter filter(p_camera, p_mouse, p_radius);
	for (int v = 0; v < int(world_verts.size()); v++) {
		if ((p_ignored && (*p_ignored)[v]) || !filter.may_touch(world_verts[v], world_verts[v]) || p_camera->is_position_behind(world_verts[v])) {
			continue;
		}
		const real_t d = p_camera->unproject_position(world_verts[v]).distance_to(p_mouse);
		if (d <= p_radius) {
			candidates.push_back({ d, v });
		}
	}
	std::sort(candidates.begin(), candidates.end());
	for (const auto &candidate : candidates) {
		if (p_xray || !is_occluded(p_camera, world_verts[candidate.second])) {
			return candidate.second;
		}
	}
	return -1;
}

bool Picker::pick_edge(const Camera3D *p_camera, const Vector2 &p_mouse, real_t p_radius, bool p_xray, ops::EdgeRef &r_edge) const {
	if (!mesh) {
		return false;
	}
	struct Candidate {
		real_t dist;
		int a;
		int b;
		real_t t;
	};
	std::vector<Candidate> candidates;
	const ScreenFilter filter(p_camera, p_mouse, p_radius);
	for (int index = 0; index < edge_table.size(); index++) {
		const int first = edge_table.first(index);
		const int second = edge_table.second(index);
		const Vector3 &wa = world_verts[first];
		const Vector3 &wb = world_verts[second];
		if (!filter.may_touch(wa, wb) || p_camera->is_position_behind(wa) || p_camera->is_position_behind(wb)) {
			continue;
		}
		const Vector2 sa = p_camera->unproject_position(wa);
		const Vector2 sb = p_camera->unproject_position(wb);
		const Vector2 seg = sb - sa;
		const real_t len_sq = seg.length_squared();
		real_t t = len_sq > 1e-9f ? std::clamp<real_t>((p_mouse - sa).dot(seg) / len_sq, 0, 1) : 0;
		const real_t d = (sa + seg * t).distance_to(p_mouse);
		if (d <= p_radius) {
			candidates.push_back({ d, first, second, t });
		}
	}
	std::sort(candidates.begin(), candidates.end(), [](const Candidate &x, const Candidate &y) { return x.dist < y.dist; });
	for (const Candidate &candidate : candidates) {
		const Vector3 point = world_verts[candidate.a].lerp(world_verts[candidate.b], std::clamp<real_t>(candidate.t, 0.05f, 0.95f));
		if (p_xray || !is_occluded(p_camera, point)) {
			r_edge = { candidate.a, candidate.b };
			return true;
		}
	}
	return false;
}

int Picker::pick_face(const Camera3D *p_camera, const Vector2 &p_mouse, Vector3 *r_position) const {
	const Vector3 origin = p_camera->project_ray_origin(p_mouse);
	const Vector3 dir = p_camera->project_ray_normal(p_mouse);
	int face = -1;
	real_t t = 0;
	ray_hit(origin, dir, std::numeric_limits<real_t>::max(), &face, &t);
	if (r_position) {
		*r_position = origin + dir * t;
	}
	return face;
}

bool Picker::nearest_face_edge(const Camera3D *p_camera, const Vector2 &p_mouse, int p_face, ops::EdgeRef &r_edge) const {
	if (!mesh || p_face < 0 || p_face >= int(mesh->faces.size())) {
		return false;
	}
	const std::vector<int> &loop = mesh->faces[p_face].verts;
	real_t best = std::numeric_limits<real_t>::max();
	bool found = false;
	for (size_t i = 0; i < loop.size(); i++) {
		const Vector3 &wa = world_verts[loop[i]];
		const Vector3 &wb = world_verts[loop[(i + 1) % loop.size()]];
		if (p_camera->is_position_behind(wa) || p_camera->is_position_behind(wb)) {
			continue;
		}
		const Vector2 sa = p_camera->unproject_position(wa);
		const Vector2 sb = p_camera->unproject_position(wb);
		const Vector2 seg = sb - sa;
		const real_t len_sq = seg.length_squared();
		const real_t t = len_sq > 1e-9f ? std::clamp<real_t>((p_mouse - sa).dot(seg) / len_sq, 0, 1) : 0;
		const real_t d = (sa + seg * t).distance_to(p_mouse);
		if (d < best) {
			best = d;
			r_edge = { loop[i], loop[(i + 1) % loop.size()] };
			found = true;
		}
	}
	return found;
}

void Picker::box_select(const Camera3D *p_camera, const Rect2 &p_rect, SelectMode p_mode, bool p_xray, Selection &r_selection, bool p_deselect) const {
	if (!mesh) {
		return;
	}
	auto inside = [&](const Vector3 &p_world) {
		return !p_camera->is_position_behind(p_world) && p_rect.has_point(p_camera->unproject_position(p_world));
	};
	auto visible = [&](const Vector3 &p_world) {
		return p_xray || !is_occluded(p_camera, p_world);
	};

	switch (p_mode) {
		case SelectMode::VERTEX:
			for (int v = 0; v < int(world_verts.size()); v++) {
				if (inside(world_verts[v]) && visible(world_verts[v])) {
					if (p_deselect) {
						r_selection.verts.erase(v);
					} else {
						r_selection.verts.insert(v);
					}
				}
			}
			break;
		case SelectMode::EDGE: {
			const EdgeMap edge_map(*mesh);
			for (const Edge &edge : edge_map.edges) {
				const Vector3 &wa = world_verts[edge.a];
				const Vector3 &wb = world_verts[edge.b];
				if (inside(wa) && inside(wb) && visible((wa + wb) * 0.5f)) {
					if (p_deselect) {
						r_selection.edges.erase(edge_key(edge.a, edge.b));
					} else {
						r_selection.edges.insert(edge_key(edge.a, edge.b));
					}
				}
			}
			break;
		}
		case SelectMode::FACE:
			for (int f = 0; f < int(mesh->faces.size()); f++) {
				Vector3 center;
				for (int v : mesh->faces[f].verts) {
					center += world_verts[v];
				}
				center /= real_t(mesh->faces[f].verts.size());
				if (inside(center) && visible(center)) {
					if (p_deselect) {
						r_selection.faces.erase(f);
					} else {
						r_selection.faces.insert(f);
					}
				}
			}
			break;
		default:
			break;
	}
}

} // namespace em::editor
