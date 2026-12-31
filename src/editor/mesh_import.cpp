#include "mesh_import.h"
#include "mesh_ops.h"

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>

#include <algorithm>

using namespace godot;

namespace em {

PolyMesh from_mesh(const Ref<Mesh> &p_mesh) {
	PolyMesh poly;
	const Ref<ArrayMesh> array_mesh = p_mesh;
	Vector3 low;
	Vector3 high;
	for (int32_t surface = 0; surface < p_mesh->get_surface_count(); surface++) {
		if (array_mesh.is_valid() && array_mesh->surface_get_primitive_type(surface) != Mesh::PRIMITIVE_TRIANGLES) {
			continue;
		}
		const Array arrays = p_mesh->surface_get_arrays(surface);
		if (arrays.size() <= Mesh::ARRAY_INDEX) {
			continue;
		}
		const PackedVector3Array positions = arrays[Mesh::ARRAY_VERTEX];
		const PackedInt32Array indices = arrays[Mesh::ARRAY_INDEX];
		const int base = int(poly.verts.size());
		for (int64_t i = 0; i < positions.size(); i++) {
			const Vector3 position = positions[i];
			low = poly.verts.empty() ? position : low.min(position);
			high = poly.verts.empty() ? position : high.max(position);
			poly.add_vertex(position);
		}
		const int64_t corners = indices.is_empty() ? positions.size() : indices.size();
		for (int64_t corner = 0; corner + 2 < corners; corner += 3) {
			int triangle[3];
			for (int i = 0; i < 3; i++) {
				triangle[i] = base + int(indices.is_empty() ? corner + i : indices[corner + i]);
			}
			poly.add_face({ triangle[0], triangle[2], triangle[1] }, surface);
		}
	}
	if (poly.faces.empty()) {
		return PolyMesh();
	}
	const Vector3 size = high - low;
	const real_t largest = std::max({ size.x, size.y, size.z });
	ops::merge_by_distance(poly, {}, largest * 0.00001f);
	poly.faces.erase(std::remove_if(poly.faces.begin(), poly.faces.end(), [&](const Face &p_face) {
		const Vector3 &corner = poly.verts[p_face.verts[0]];
		return (poly.verts[p_face.verts[1]] - corner).cross(poly.verts[p_face.verts[2]] - corner).length() < largest * largest * 1e-12f;
	}),
			poly.faces.end());
	ops::limited_dissolve(poly, {}, 0.1f);
	poly.remove_unused_vertices();
	return poly;
}

} // namespace em
