#pragma once

#include "../poly_mesh.h"

#include <godot_cpp/variant/transform3d.hpp>

#include <vector>

namespace em::ops {

struct EdgeRef {
	int a = 0;
	int b = 0;
};

void transform_vertices(PolyMesh &r_mesh, const std::vector<int> &p_verts, const godot::Transform3D &p_transform);

std::vector<int> extrude_faces(PolyMesh &r_mesh, const std::vector<int> &p_faces, real_t p_distance, std::vector<int> *r_moved_verts = nullptr);

std::vector<EdgeRef> extrude_edges(PolyMesh &r_mesh, const std::vector<EdgeRef> &p_edges, const Vector3 &p_offset, std::vector<int> *r_new_verts = nullptr);

std::vector<int> inset_faces(PolyMesh &r_mesh, const std::vector<int> &p_faces, real_t p_thickness, real_t p_depth, bool p_individual);

std::vector<int> bevel_edges(PolyMesh &r_mesh, const std::vector<EdgeRef> &p_edges, real_t p_width, int p_segments = 1, int *r_skipped = nullptr);

std::vector<int> bevel_vertices(PolyMesh &r_mesh, const std::vector<int> &p_verts, real_t p_width, int p_segments = 1, int *r_skipped = nullptr);

std::vector<EdgeRef> loop_cut(PolyMesh &r_mesh, const EdgeRef &p_start, int p_cuts, real_t p_slide);

void delete_faces(PolyMesh &r_mesh, const std::vector<int> &p_faces);
void delete_vertices(PolyMesh &r_mesh, const std::vector<int> &p_verts);
void delete_edges(PolyMesh &r_mesh, const std::vector<EdgeRef> &p_edges);
void delete_only_faces(PolyMesh &r_mesh, const std::vector<int> &p_faces);
void flip_faces(PolyMesh &r_mesh, const std::vector<int> &p_faces);
void set_face_material(PolyMesh &r_mesh, const std::vector<int> &p_faces, int p_material);
void set_face_texture(PolyMesh &r_mesh, const std::vector<int> &p_faces, const FaceTexture &p_texture);
void fit_face_texture(PolyMesh &r_mesh, const std::vector<int> &p_faces, real_t p_uv_scale);

std::vector<int> dissolve_faces(PolyMesh &r_mesh, const std::vector<int> &p_faces);
std::vector<int> dissolve_edges(PolyMesh &r_mesh, const std::vector<EdgeRef> &p_edges);
std::vector<int> dissolve_vertices(PolyMesh &r_mesh, const std::vector<int> &p_verts);
std::vector<int> limited_dissolve(PolyMesh &r_mesh, const std::vector<int> &p_faces, real_t p_max_angle_degrees);

std::vector<int> bridge_edges(PolyMesh &r_mesh, const std::vector<EdgeRef> &p_edges);
std::vector<int> bridge_faces(PolyMesh &r_mesh, const std::vector<int> &p_faces);
int fill_vertices(PolyMesh &r_mesh, const std::vector<int> &p_verts, const Vector3 &p_facing);

enum class MergeMode {
	CENTER,
	FIRST,
	LAST,
	COLLAPSE,
};
int merge_vertices(PolyMesh &r_mesh, const std::vector<int> &p_verts, MergeMode p_mode);
int merge_by_distance(PolyMesh &r_mesh, const std::vector<int> &p_verts, real_t p_distance);
int merge_onto_others(PolyMesh &r_mesh, std::vector<int> &r_verts, real_t p_distance);

void split_faces(PolyMesh &r_mesh, const std::vector<int> &p_faces);
std::vector<int> duplicate_faces(PolyMesh &r_mesh, const std::vector<int> &p_faces, const std::vector<int> &p_loose_verts, std::vector<int> *r_new_verts = nullptr);

std::vector<EdgeRef> boundary_edges(const PolyMesh &p_mesh, const std::vector<int> &p_faces);
std::vector<EdgeRef> non_manifold_edges(const PolyMesh &p_mesh);

} // namespace em::ops
