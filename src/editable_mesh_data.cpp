#include "editable_mesh_data.h"

#ifdef TOOLS_ENABLED
#include "editor/packed_arrays.h"
#include "editor/snapshot_change.h"
#endif

#include <godot_cpp/classes/material.hpp>
#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/packed_vector2_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <algorithm>
#include <cmath>
#include <map>

static constexpr int64_t TEXTURE_VALUES = 5;

void EditableMeshData::_bind_methods() {
	ClassDB::bind_method(D_METHOD("get_snapshot"), &EditableMeshData::get_snapshot);
	ClassDB::bind_method(D_METHOD("set_snapshot", "snapshot"), &EditableMeshData::set_snapshot);
	ADD_PROPERTY(PropertyInfo(Variant::DICTIONARY, "surface_data", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_STORAGE), "set_snapshot", "get_snapshot");

	ClassDB::bind_method(D_METHOD("get_vertex_count"), &EditableMeshData::get_vertex_count);
	ClassDB::bind_method(D_METHOD("get_face_count"), &EditableMeshData::get_face_count);

#ifdef TOOLS_ENABLED
	ClassDB::bind_method(D_METHOD("get_change_from", "before"), &EditableMeshData::get_change_from);
	ClassDB::bind_method(D_METHOD("apply_change", "change", "forward"), &EditableMeshData::apply_change);
	ClassDB::bind_method(D_METHOD("get_edge_count"), &EditableMeshData::get_edge_count);
	ClassDB::bind_method(D_METHOD("get_vertex", "index"), &EditableMeshData::get_vertex);
	ClassDB::bind_method(D_METHOD("set_vertex", "index", "position"), &EditableMeshData::set_vertex);
	ClassDB::bind_method(D_METHOD("get_vertices"), &EditableMeshData::get_vertices);
	ClassDB::bind_method(D_METHOD("get_face_vertices", "face"), &EditableMeshData::get_face_vertices);
	ClassDB::bind_method(D_METHOD("get_face_material", "face"), &EditableMeshData::get_face_material);
	ClassDB::bind_method(D_METHOD("get_face_texture", "face"), &EditableMeshData::get_face_texture);
	ClassDB::bind_method(D_METHOD("get_face_normal", "face"), &EditableMeshData::get_face_normal);
	ClassDB::bind_method(D_METHOD("get_face_center", "face"), &EditableMeshData::get_face_center);
	ClassDB::bind_method(D_METHOD("get_edges"), &EditableMeshData::get_edges);

	ClassDB::bind_method(D_METHOD("is_closed_manifold"), &EditableMeshData::is_closed_manifold);
	ClassDB::bind_method(D_METHOD("validate"), &EditableMeshData::validate);
	ClassDB::bind_method(D_METHOD("build_array_mesh", "uv_scale", "smooth_angle_degrees", "materials"), &EditableMeshData::build_array_mesh, DEFVAL(1.0), DEFVAL(0.0), DEFVAL(Array()));
#endif
}

#ifdef TOOLS_ENABLED
void EditableMeshData::set_poly(const em::PolyMesh &p_poly) {
	poly = p_poly;
	emit_changed();
}

#endif

Dictionary EditableMeshData::get_snapshot() const {
	PackedInt32Array sizes;
	PackedInt32Array indices;
	PackedInt32Array materials;
	int64_t corners = 0;
	for (const em::Face &face : poly.faces) {
		corners += int64_t(face.verts.size());
	}
	sizes.resize(int64_t(poly.faces.size()));
	materials.resize(int64_t(poly.faces.size()));
	indices.resize(corners);
	int32_t *size_out = sizes.ptrw();
	int32_t *material_out = materials.ptrw();
	int32_t *index_out = indices.ptrw();
	for (const em::Face &face : poly.faces) {
		*size_out++ = int32_t(face.verts.size());
		*material_out++ = face.material;
		index_out = std::copy(face.verts.begin(), face.verts.end(), index_out);
	}
	PackedVector3Array vertices;
	vertices.resize(int64_t(poly.verts.size()));
	std::copy(poly.verts.begin(), poly.verts.end(), vertices.ptrw());
	Dictionary snapshot;
	snapshot["vertices"] = vertices;
	snapshot["face_sizes"] = sizes;
	snapshot["face_indices"] = indices;
	snapshot["face_materials"] = materials;
	const bool textured = std::any_of(poly.faces.begin(), poly.faces.end(), [](const em::Face &p_face) { return !p_face.texture.is_default(); });
	if (textured) {
		PackedFloat32Array textures;
		textures.resize(int64_t(poly.faces.size()) * TEXTURE_VALUES);
		float *out = textures.ptrw();
		for (const em::Face &face : poly.faces) {
			*out++ = face.texture.offset.x;
			*out++ = face.texture.offset.y;
			*out++ = face.texture.rotation;
			*out++ = face.texture.scale.x;
			*out++ = face.texture.scale.y;
		}
		snapshot["face_textures"] = textures;
	}
	return snapshot;
}

void EditableMeshData::set_snapshot(const Dictionary &p_snapshot) {
	const PackedVector3Array vertices = p_snapshot.get("vertices", PackedVector3Array());
	const PackedInt32Array sizes = p_snapshot.get("face_sizes", PackedInt32Array());
	const PackedInt32Array indices = p_snapshot.get("face_indices", PackedInt32Array());
	const PackedInt32Array materials = p_snapshot.get("face_materials", PackedInt32Array());
	const PackedFloat32Array textures = p_snapshot.get("face_textures", PackedFloat32Array());

	em::PolyMesh loaded;
	loaded.verts.resize(size_t(vertices.size()));
	for (int64_t i = 0; i < vertices.size(); i++) {
		loaded.verts[i] = vertices[i];
	}
	int64_t cursor = 0;
	for (int64_t f = 0; f < sizes.size(); f++) {
		const int32_t count = sizes[f];
		if (count < 0 || cursor + count > indices.size()) {
			UtilityFunctions::push_error("EditableMeshData: face data is truncated; stopping at face ", f, ".");
			break;
		}
		em::Face face;
		face.material = f < materials.size() ? materials[f] : 0;
		if ((f + 1) * TEXTURE_VALUES <= textures.size()) {
			const float *values = textures.ptr() + f * TEXTURE_VALUES;
			face.texture = { Vector2(values[0], values[1]), values[2], Vector2(values[3], values[4]) };
		}
		for (int32_t i = 0; i < count; i++) {
			face.verts.push_back(indices[cursor + i]);
		}
		cursor += count;
		loaded.faces.push_back(std::move(face));
	}
	const std::string problem = loaded.validate();
	if (!problem.empty()) {
		UtilityFunctions::push_error("EditableMeshData: invalid surface data (", String(problem.c_str()), ").");
		return;
	}
	poly = std::move(loaded);
	emit_changed();
}

#ifdef TOOLS_ENABLED
Dictionary EditableMeshData::get_change_from(const Dictionary &p_before) const {
	return em::make_change(p_before, get_snapshot());
}

void EditableMeshData::apply_change(const Dictionary &p_change, bool p_forward) {
	Dictionary snapshot = get_snapshot();
	ERR_FAIL_COND_MSG(!em::apply_change(snapshot, p_change, p_forward), "EditableMeshData: the mesh was changed outside the undo history, so this step cannot be undone or redone.");
	set_snapshot(snapshot);
}

int EditableMeshData::get_edge_count() const {
	return int(em::EdgeMap(poly).edges.size());
}

Vector3 EditableMeshData::get_vertex(int p_index) const {
	ERR_FAIL_INDEX_V(p_index, int(poly.verts.size()), Vector3());
	return poly.verts[p_index];
}

void EditableMeshData::set_vertex(int p_index, const Vector3 &p_position) {
	ERR_FAIL_INDEX(p_index, int(poly.verts.size()));
	poly.verts[p_index] = p_position;
	emit_changed();
}

PackedVector3Array EditableMeshData::get_vertices() const {
	PackedVector3Array out;
	out.resize(int64_t(poly.verts.size()));
	for (size_t i = 0; i < poly.verts.size(); i++) {
		out.set(int64_t(i), poly.verts[i]);
	}
	return out;
}

PackedInt32Array EditableMeshData::get_face_vertices(int p_face) const {
	ERR_FAIL_INDEX_V(p_face, int(poly.faces.size()), PackedInt32Array());
	return em::from_indices(poly.faces[p_face].verts);
}

int EditableMeshData::get_face_material(int p_face) const {
	ERR_FAIL_INDEX_V(p_face, int(poly.faces.size()), 0);
	return poly.faces[p_face].material;
}

Dictionary EditableMeshData::get_face_texture(int p_face) const {
	ERR_FAIL_INDEX_V(p_face, int(poly.faces.size()), Dictionary());
	const em::FaceTexture &texture = poly.faces[p_face].texture;
	Dictionary out;
	out["offset"] = texture.offset;
	out["rotation"] = texture.rotation;
	out["scale"] = texture.scale;
	return out;
}

Vector3 EditableMeshData::get_face_normal(int p_face) const {
	ERR_FAIL_INDEX_V(p_face, int(poly.faces.size()), Vector3());
	return poly.face_normal(p_face);
}

Vector3 EditableMeshData::get_face_center(int p_face) const {
	ERR_FAIL_INDEX_V(p_face, int(poly.faces.size()), Vector3());
	return poly.face_center(p_face);
}

PackedInt32Array EditableMeshData::get_edges() const {
	const em::EdgeMap edges(poly);
	std::vector<em::ops::EdgeRef> refs;
	refs.reserve(edges.edges.size());
	for (const em::Edge &edge : edges.edges) {
		refs.push_back({ edge.a, edge.b });
	}
	return em::from_edges(refs);
}

String EditableMeshData::validate() const {
	return String(poly.validate().c_str());
}

#endif

void EditableMeshData::fill_array_mesh(const Ref<ArrayMesh> &r_mesh, const em::PolyMesh &p_poly, real_t p_uv_scale, real_t p_smooth_angle_degrees, const Array &p_materials) {
	ERR_FAIL_COND(r_mesh.is_null());
	r_mesh->clear_surfaces();

	const int face_count = int(p_poly.faces.size());
	std::vector<Vector3> face_normals(face_count);
	std::vector<Vector3> face_area_normals(face_count);
	for (int f = 0; f < face_count; f++) {
		face_area_normals[f] = p_poly.face_area_normal(f);
		const real_t length = face_area_normals[f].length();
		face_normals[f] = length > 1e-12 ? face_area_normals[f] / length : Vector3();
	}

	const bool smooth = p_smooth_angle_degrees > 0.0;
	const real_t smooth_cos = std::cos(p_smooth_angle_degrees * real_t(3.14159265358979323846 / 180.0));
	std::vector<int> vertex_starts;
	std::vector<int> vertex_faces;
	if (smooth) {
		vertex_starts.assign(p_poly.verts.size() + 1, 0);
		for (const em::Face &face : p_poly.faces) {
			for (int vertex : face.verts) {
				vertex_starts[vertex + 1]++;
			}
		}
		for (size_t vertex = 0; vertex < p_poly.verts.size(); vertex++) {
			vertex_starts[vertex + 1] += vertex_starts[vertex];
		}
		vertex_faces.resize(vertex_starts.back());
		std::vector<int> next = vertex_starts;
		for (int f = 0; f < face_count; f++) {
			for (int vertex : p_poly.faces[f].verts) {
				vertex_faces[next[vertex]++] = f;
			}
		}
	}
	auto corner_normal = [&](int f, int v) {
		if (!smooth) {
			return face_normals[f];
		}
		Vector3 sum;
		for (int entry = vertex_starts[v]; entry < vertex_starts[v + 1]; entry++) {
			const int other = vertex_faces[entry];
			if (face_normals[other].dot(face_normals[f]) >= smooth_cos - 1e-5) {
				sum += face_area_normals[other];
			}
		}
		return sum.length_squared() > 1e-20 ? sum.normalized() : face_normals[f];
	};

	std::map<int, std::vector<int>> faces_by_material;
	for (int f = 0; f < face_count; f++) {
		faces_by_material[p_poly.faces[f].material].push_back(f);
	}

	const real_t uv_scale = p_uv_scale == 0 ? 1 : p_uv_scale;
	std::vector<int> tris;
	for (const auto &group : faces_by_material) {
		int64_t capacity = 0;
		for (int f : group.second) {
			capacity += std::max<int64_t>(int64_t(p_poly.faces[f].verts.size()) - 2, 0) * 3;
		}
		PackedVector3Array positions;
		PackedVector3Array normals;
		PackedVector2Array uvs;
		PackedFloat32Array tangents;
		positions.resize(capacity);
		normals.resize(capacity);
		uvs.resize(capacity);
		tangents.resize(capacity * 4);
		Vector3 *position_out = positions.ptrw();
		Vector3 *normal_out = normals.ptrw();
		Vector2 *uv_out = uvs.ptrw();
		float *tangent_out = tangents.ptrw();
		int64_t written = 0;

		for (int f : group.second) {
			tris.clear();
			p_poly.triangulate_face(f, tris, face_normals[f]);
			const em::FaceTexture &texture = p_poly.faces[f].texture;
			const bool placed = !texture.is_default();
			for (size_t t = 0; t + 2 < tris.size() && written + 3 <= capacity; t += 3) {
				// Stored counter-clockwise; Godot's front faces are clockwise.
				const int corner[3] = { tris[t], tris[t + 2], tris[t + 1] };
				Vector3 p[3];
				Vector2 uv[3];
				for (int c = 0; c < 3; c++) {
					p[c] = p_poly.verts[corner[c]];
					const Vector2 point = em::box_uv(p[c], face_normals[f]);
					uv[c] = (placed ? texture.map(point) : point) / uv_scale;
				}

				const Vector3 e1 = p[1] - p[0];
				const Vector3 e2 = p[2] - p[0];
				const Vector2 d1 = uv[1] - uv[0];
				const Vector2 d2 = uv[2] - uv[0];
				const real_t det = d1.x * d2.y - d2.x * d1.y;
				const Vector3 tangent = std::abs(det) > 1e-12 ? (e1 * d2.y - e2 * d1.y) / det : e1;
				const Vector3 bitangent = std::abs(det) > 1e-12 ? (e2 * d1.x - e1 * d2.x) / det : e2;

				Vector3 normal;
				Vector3 corner_tangent;
				float handedness = 1;
				for (int c = 0; c < 3; c++) {
					if (c == 0 || smooth) {
						normal = corner_normal(f, corner[c]);
						corner_tangent = tangent - normal * normal.dot(tangent);
						corner_tangent = corner_tangent.length_squared() > 1e-20 ? corner_tangent.normalized() : Vector3(1, 0, 0);
						handedness = normal.cross(corner_tangent).dot(bitangent) < 0 ? -1 : 1;
					}
					position_out[written] = p[c];
					normal_out[written] = normal;
					uv_out[written] = uv[c];
					tangent_out[written * 4] = corner_tangent.x;
					tangent_out[written * 4 + 1] = corner_tangent.y;
					tangent_out[written * 4 + 2] = corner_tangent.z;
					tangent_out[written * 4 + 3] = handedness;
					written++;
				}
			}
		}
		if (written == 0) {
			continue;
		}
		if (written < capacity) {
			positions.resize(written);
			normals.resize(written);
			uvs.resize(written);
			tangents.resize(written * 4);
		}

		Array arrays;
		arrays.resize(Mesh::ARRAY_MAX);
		arrays[Mesh::ARRAY_VERTEX] = positions;
		arrays[Mesh::ARRAY_NORMAL] = normals;
		arrays[Mesh::ARRAY_TANGENT] = tangents;
		arrays[Mesh::ARRAY_TEX_UV] = uvs;
		r_mesh->add_surface_from_arrays(Mesh::PRIMITIVE_TRIANGLES, arrays);

		const int32_t surface = r_mesh->get_surface_count() - 1;
		r_mesh->surface_set_name(surface, vformat("material_%d", group.first));
		if (group.first >= 0 && group.first < p_materials.size()) {
			const Ref<Material> material = p_materials[group.first];
			if (material.is_valid()) {
				r_mesh->surface_set_material(surface, material);
			}
		}
	}
}

#ifdef TOOLS_ENABLED
Ref<ArrayMesh> EditableMeshData::build_array_mesh(real_t p_uv_scale, real_t p_smooth_angle_degrees, const Array &p_materials) const {
	Ref<ArrayMesh> mesh;
	mesh.instantiate();
	fill_array_mesh(mesh, poly, p_uv_scale, p_smooth_angle_degrees, p_materials);
	return mesh;
}
#endif
