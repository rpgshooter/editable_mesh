#include "knife.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <set>

namespace em::ops {

namespace {

bool contains(const std::vector<int> &p_items, int p_item) {
	return std::find(p_items.begin(), p_items.end(), p_item) != p_items.end();
}

std::vector<int> faces_with(const PolyMesh &p_mesh, int p_vert) {
	std::vector<int> faces;
	for (int f = 0; f < int(p_mesh.faces.size()); f++) {
		if (contains(p_mesh.faces[f].verts, p_vert)) {
			faces.push_back(f);
		}
	}
	return faces;
}

bool inside_face(const PolyMesh &p_mesh, int p_face, const Vector3 &p_position) {
	const Vector3 normal = p_mesh.face_area_normal(p_face).abs();
	const int skip = normal.x >= normal.y && normal.x >= normal.z ? 0 : (normal.y >= normal.z ? 1 : 2);
	const int u = (skip + 1) % 3;
	const int v = (skip + 2) % 3;
	const std::vector<int> &loop = p_mesh.faces[p_face].verts;
	bool inside = false;
	for (size_t i = 0; i < loop.size(); i++) {
		const Vector3 &a = p_mesh.verts[loop[i]];
		const Vector3 &b = p_mesh.verts[loop[(i + 1) % loop.size()]];
		if ((a[v] > p_position[v]) != (b[v] > p_position[v]) && p_position[u] < (b[u] - a[u]) * (p_position[v] - a[v]) / (b[v] - a[v]) + a[u]) {
			inside = !inside;
		}
	}
	return inside;
}

struct Slice {
	Vector3 origin;
	Vector3 normal;
	Vector3 across;
	Vector3 forward;
	Vector3 eye;
	bool orthogonal;
	real_t tolerance;

	real_t height(const Vector3 &p_position) const { return (p_position - origin).dot(normal); }
	real_t progress(const Vector3 &p_position) const {
		const Vector3 offset = p_position - eye;
		return orthogonal ? offset.dot(across) : offset.dot(across) / std::max<real_t>(offset.dot(forward), 1e-6f);
	}
	bool faces_eye(const PolyMesh &p_mesh, int p_face) const {
		const Vector3 normal_of_face = p_mesh.face_area_normal(p_face);
		return (orthogonal ? -forward : eye - p_mesh.face_center(p_face)).dot(normal_of_face) > 0;
	}
};

struct Hit {
	int face = -1;
	int vert = -1;
	EdgeRef edge = { -1, -1 };
	Vector3 position;
	real_t progress = std::numeric_limits<real_t>::max();
};

Hit next_hit(const PolyMesh &p_mesh, int p_face, int p_from_vert, const Vector3 &p_from, const Slice &p_slice, real_t p_margin) {
	const std::vector<int> &loop = p_mesh.faces[p_face].verts;
	const int count = int(loop.size());
	const real_t from_progress = p_slice.progress(p_from);
	std::vector<Hit> hits;
	for (int i = 0; i < count; i++) {
		const int a = loop[i];
		const int b = loop[(i + 1) % count];
		const real_t height_a = p_slice.height(p_mesh.verts[a]);
		const real_t height_b = p_slice.height(p_mesh.verts[b]);
		Hit hit;
		hit.face = p_face;
		if (std::abs(height_a) <= p_slice.tolerance) {
			hit.vert = a;
			hit.position = p_mesh.verts[a];
		} else if (height_a * height_b < 0 && std::abs(height_b) > p_slice.tolerance) {
			hit.edge = { a, b };
			hit.position = p_mesh.verts[a].lerp(p_mesh.verts[b], height_a / (height_a - height_b));
		} else {
			continue;
		}
		hit.progress = p_slice.progress(hit.position);
		if (hit.progress > from_progress + p_margin && (hit.vert < 0 || hit.vert != p_from_vert)) {
			hits.push_back(hit);
		}
	}
	std::sort(hits.begin(), hits.end(), [](const Hit &p_first, const Hit &p_second) { return p_first.progress < p_second.progress; });
	if (hits.empty()) {
		return Hit();
	}
	const Hit &nearest = hits.front();
	const bool along_edge = p_from_vert >= 0 && nearest.vert >= 0 && (p_mesh.face_has_directed_edge(p_face, p_from_vert, nearest.vert) || p_mesh.face_has_directed_edge(p_face, nearest.vert, p_from_vert));
	return along_edge || inside_face(p_mesh, p_face, (p_from + nearest.position) * 0.5f) ? nearest : Hit();
}

} // namespace

int Knife::insert_on_edge(PolyMesh &r_mesh, const EdgeRef &p_edge, const Vector3 &p_position) {
	const int vert = r_mesh.add_vertex(p_position);
	for (Face &item : r_mesh.faces) {
		const int count = int(item.verts.size());
		for (int i = 0; i < count; i++) {
			if (edge_key(item.verts[i], item.verts[(i + 1) % count]) == edge_key(p_edge.a, p_edge.b)) {
				item.verts.insert(item.verts.begin() + i + 1, vert);
				break;
			}
		}
	}
	for (EdgeRef &cut : cuts) {
		if (edge_key(cut.a, cut.b) == edge_key(p_edge.a, p_edge.b)) {
			const int end = cut.b;
			cut.b = vert;
			cuts.push_back({ vert, end });
			break;
		}
	}
	added.push_back(vert);
	return vert;
}

int Knife::split(PolyMesh &r_mesh, int p_face, int p_end) {
	if (start < 0 || start == p_end) {
		return -1;
	}
	const std::vector<int> loop = r_mesh.faces[p_face].verts;
	const int count = int(loop.size());
	const int from = r_mesh.face_corner(p_face, start);
	const int to = r_mesh.face_corner(p_face, p_end);
	if (from < 0 || to < 0) {
		return -1;
	}
	if (inner.empty() && ((from + 1) % count == to || (to + 1) % count == from)) {
		cuts.push_back({ start, p_end });
		return -1;
	}
	std::vector<int> path = { start };
	for (const Vector3 &position : inner) {
		path.push_back(r_mesh.add_vertex(position));
	}
	path.push_back(p_end);
	for (size_t i = 0; i + 1 < path.size(); i++) {
		cuts.push_back({ path[i], path[i + 1] });
	}
	std::vector<int> first;
	for (int i = from; i != to; i = (i + 1) % count) {
		first.push_back(loop[i]);
	}
	first.insert(first.end(), path.rbegin(), path.rend() - 1);
	std::vector<int> second;
	for (int i = to; i != from; i = (i + 1) % count) {
		second.push_back(loop[i]);
	}
	second.insert(second.end(), path.begin(), path.end() - 1);
	r_mesh.faces[p_face].verts = std::move(first);
	return r_mesh.add_face(std::move(second), r_mesh.faces[p_face]);
}

bool Knife::walk(PolyMesh &r_mesh, const KnifePoint &p_target, const KnifeView &p_view) {
	int target = p_target.vert;
	if (target < 0 && p_target.edge.a >= 0) {
		target = insert_on_edge(r_mesh, p_target.edge, p_target.position);
	}
	const Vector3 end = target >= 0 ? r_mesh.verts[target] : p_target.position;
	if (!has_line()) {
		if (target >= 0) {
			start = target;
		} else {
			face = p_target.face;
			inner.push_back(end);
		}
		return true;
	}

	const Vector3 begin = last_position(r_mesh);
	Slice slice;
	slice.origin = begin;
	slice.eye = p_view.eye;
	slice.orthogonal = p_view.orthogonal;
	slice.forward = (p_view.orthogonal ? p_view.direction : (begin + end) * 0.5f - p_view.eye).normalized();
	slice.across = (end - begin) - slice.forward * (end - begin).dot(slice.forward);
	const real_t length = slice.across.length();
	if (length < 1e-6f) {
		return false;
	}
	slice.across /= length;
	slice.normal = slice.forward.cross(slice.across).normalized();
	slice.tolerance = std::max<real_t>(length * 1e-4f, 1e-6f);
	const real_t target_progress = slice.progress(end);
	const real_t margin = (target_progress - slice.progress(begin)) * 1e-4f;
	if (margin <= 0) {
		return false;
	}

	std::vector<int> target_faces = { p_target.face };
	for (size_t guard = r_mesh.faces.size() * 4 + 16; guard > 0; guard--) {
		if (target >= 0 && start == target && inner.empty()) {
			return true;
		}
		const Vector3 from = last_position(r_mesh);
		const int from_vert = inner.empty() ? start : -1;
		const std::vector<int> candidates = inner.empty() ? faces_with(r_mesh, start) : std::vector<int>{ face };
		Hit best;
		for (int candidate : candidates) {
			if (!slice.faces_eye(r_mesh, candidate)) {
				continue;
			}
			const Hit hit = next_hit(r_mesh, candidate, from_vert, from, slice, margin);
			if (target < 0 && contains(target_faces, candidate) && (hit.face < 0 || hit.progress >= target_progress - margin) && inside_face(r_mesh, candidate, (from + end) * 0.5f)) {
				face = candidate;
				inner.push_back(end);
				return true;
			}
			if (hit.progress < best.progress) {
				best = hit;
			}
		}
		if (best.face < 0 || best.progress > target_progress + margin) {
			return false;
		}
		const int reached = best.vert >= 0 ? best.vert : insert_on_edge(r_mesh, best.edge, best.position);
		const int piece = split(r_mesh, best.face, reached);
		if (piece >= 0 && contains(target_faces, best.face)) {
			target_faces.push_back(piece);
		}
		start = reached;
		face = -1;
		inner.clear();
	}
	return false;
}

bool Knife::add_point(PolyMesh &r_mesh, const KnifePoint &p_target, const KnifeView &p_view) {
	PolyMesh mesh = r_mesh;
	Knife next = *this;
	if (!next.walk(mesh, p_target, p_view)) {
		return false;
	}
	r_mesh = std::move(mesh);
	*this = std::move(next);
	return true;
}

std::vector<Vector3> Knife::open_line(const PolyMesh &p_mesh) const {
	std::vector<Vector3> line;
	if (start >= 0) {
		line.push_back(p_mesh.verts[start]);
	}
	line.insert(line.end(), inner.begin(), inner.end());
	return line;
}

void Knife::end_line() {
	start = -1;
	face = -1;
	inner.clear();
}

std::vector<EdgeRef> Knife::finish(PolyMesh &r_mesh) {
	std::map<int, std::set<int>> neighbours;
	for (int vert : added) {
		neighbours[vert];
	}
	for (const Face &item : r_mesh.faces) {
		const int count = int(item.verts.size());
		for (int i = 0; i < count; i++) {
			auto entry = neighbours.find(item.verts[i]);
			if (entry != neighbours.end()) {
				entry->second.insert(item.verts[(i + 1) % count]);
				entry->second.insert(item.verts[(i + count - 1) % count]);
			}
		}
	}
	std::vector<char> unused(r_mesh.verts.size(), 0);
	for (const auto &entry : neighbours) {
		unused[entry.first] = entry.second.size() == 2;
	}
	std::vector<int> compact(r_mesh.verts.size(), -1);
	std::vector<Vector3> kept;
	for (size_t vert = 0; vert < r_mesh.verts.size(); vert++) {
		if (!unused[vert]) {
			compact[vert] = int(kept.size());
			kept.push_back(r_mesh.verts[vert]);
		}
	}
	r_mesh.verts = std::move(kept);
	for (Face &item : r_mesh.faces) {
		std::vector<int> loop;
		for (int vert : item.verts) {
			if (compact[vert] >= 0) {
				loop.push_back(compact[vert]);
			}
		}
		item.verts = std::move(loop);
	}
	std::vector<EdgeRef> result;
	for (const EdgeRef &cut : cuts) {
		if (compact[cut.a] >= 0 && compact[cut.b] >= 0) {
			result.push_back({ compact[cut.a], compact[cut.b] });
		}
	}
	*this = Knife();
	return result;
}

KnifePoint locate_on_surface(const PolyMesh &p_mesh, const Vector3 &p_position, const Vector3 &p_direction) {
	KnifePoint point;
	point.position = p_position;
	const real_t reach = 1e-4f;
	for (int vert = 0; vert < int(p_mesh.verts.size()); vert++) {
		if (p_mesh.verts[vert].distance_to(p_position) <= reach) {
			point.vert = vert;
			return point;
		}
	}
	real_t nearest = std::numeric_limits<real_t>::max();
	for (int f = 0; f < int(p_mesh.faces.size()); f++) {
		const std::vector<int> &loop = p_mesh.faces[f].verts;
		for (size_t i = 0; i < loop.size(); i++) {
			const Vector3 &a = p_mesh.verts[loop[i]];
			const Vector3 along = p_mesh.verts[loop[(i + 1) % loop.size()]] - a;
			const real_t t = std::clamp<real_t>((p_position - a).dot(along) / std::max<real_t>(along.length_squared(), 1e-12f), 0, 1);
			if ((a + along * t).distance_to(p_position) <= reach) {
				point.edge = { loop[i], loop[(i + 1) % loop.size()] };
				return point;
			}
		}
		const Vector3 normal = p_mesh.face_normal(f);
		const real_t distance = std::abs(normal.dot(p_position - p_mesh.face_center(f)));
		if (normal.dot(p_direction) < 0 && distance < nearest && inside_face(p_mesh, f, p_position)) {
			nearest = distance;
			point.face = f;
		}
	}
	return point;
}

} // namespace em::ops
