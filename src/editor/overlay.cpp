#include "overlay.h"

#include <godot_cpp/classes/editor_interface.hpp>
#include <godot_cpp/variant/packed_color_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>
#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/classes/shader.hpp>

#include <algorithm>

namespace em::editor {

namespace {

const Color EDGE_COLOR(0.0, 0.0, 0.0, 0.85);
const Color EDGE_SELECTED(1.0, 0.62, 0.15, 1.0);
const Color EDGE_HOVER(1.0, 1.0, 1.0, 1.0);
const Color VERT_COLOR(0.05, 0.05, 0.05, 1.0);
const Color VERT_SELECTED(1.0, 0.62, 0.15, 1.0);
const Color VERT_HOVER(1.0, 1.0, 1.0, 1.0);
const Color FACE_SELECTED(1.0, 0.55, 0.1, 0.28);
const Color FACE_HOVER(1.0, 1.0, 1.0, 0.12);
const Color PREVIEW_COLOR(1.0, 0.9, 0.2, 1.0);

// Reverse-Z: a positive bias draws over the surface.
String make_shader_code(bool p_xray, real_t p_bias, bool p_points) {
	String code = "shader_type spatial;\nrender_mode unshaded, cull_disabled, shadows_disabled, depth_draw_never, blend_mix";
	if (p_xray) {
		code += ", depth_test_disabled";
	}
	code += ";\nuniform float point_size = 6.0;\n";
	code += "void vertex() {\n\tPOSITION = PROJECTION_MATRIX * MODELVIEW_MATRIX * vec4(VERTEX, 1.0);\n";
	code += vformat("\tPOSITION.z += %f * POSITION.w;\n", p_bias);
	if (p_points) {
		code += "\tPOINT_SIZE = point_size;\n";
	}
	code += "}\nvoid fragment() {\n\tALBEDO = COLOR.rgb;\n\tALPHA = COLOR.a;\n}\n";
	return code;
}

Ref<ShaderMaterial> make_material(bool p_xray, real_t p_bias, bool p_points, int p_priority) {
	Ref<Shader> shader;
	shader.instantiate();
	shader->set_code(make_shader_code(p_xray, p_bias, p_points));
	Ref<ShaderMaterial> material;
	material.instantiate();
	material->set_shader(shader);
	material->set_render_priority(p_priority);
	if (p_points) {
		material->set_shader_parameter("point_size", 7.0 * EditorInterface::get_singleton()->get_editor_scale());
	}
	return material;
}

void add_surface(const Ref<ArrayMesh> &p_mesh, Mesh::PrimitiveType p_type, const Ref<ShaderMaterial> &p_material, const std::vector<Vector3> &p_points, const std::vector<Color> &p_colors) {
	if (p_points.empty()) {
		return;
	}
	PackedVector3Array points;
	points.resize(int64_t(p_points.size()));
	std::copy(p_points.begin(), p_points.end(), points.ptrw());
	PackedColorArray colors;
	colors.resize(int64_t(p_colors.size()));
	std::copy(p_colors.begin(), p_colors.end(), colors.ptrw());
	Array arrays;
	arrays.resize(Mesh::ARRAY_MAX);
	arrays[Mesh::ARRAY_VERTEX] = points;
	arrays[Mesh::ARRAY_COLOR] = colors;
	p_mesh->add_surface_from_arrays(p_type, arrays);
	p_mesh->surface_set_material(p_mesh->get_surface_count() - 1, p_material);
}

} // namespace

Overlay::~Overlay() {
	detach();
}

void Overlay::ensure_materials() {
	if (face_material.is_valid()) {
		return;
	}
	face_material = make_material(xray, 0.0005f, false, 1);
	line_material = make_material(xray, 0.001f, false, 2);
	highlight_line_material = make_material(xray, 0.001f, false, 3);
	point_material = make_material(xray, 0.0015f, true, 4);
	highlight_point_material = make_material(xray, 0.0015f, true, 5);
}

void Overlay::attach(const RID &p_scenario) {
	detach();
	ensure_materials();
	if (mesh.is_null()) {
		mesh.instantiate();
		highlight_mesh.instantiate();
	}
	RenderingServer *rs = RenderingServer::get_singleton();
	instance = rs->instance_create2(mesh->get_rid(), p_scenario);
	rs->instance_geometry_set_cast_shadows_setting(instance, RenderingServer::SHADOW_CASTING_SETTING_OFF);
	highlight_instance = rs->instance_create2(highlight_mesh->get_rid(), p_scenario);
	rs->instance_geometry_set_cast_shadows_setting(highlight_instance, RenderingServer::SHADOW_CASTING_SETTING_OFF);
}

void Overlay::detach() {
	if (instance.is_valid()) {
		RenderingServer::get_singleton()->free_rid(instance);
		instance = RID();
	}
	if (highlight_instance.is_valid()) {
		RenderingServer::get_singleton()->free_rid(highlight_instance);
		highlight_instance = RID();
	}
	if (mesh.is_valid()) {
		mesh->clear_surfaces();
		highlight_mesh->clear_surfaces();
	}
}

void Overlay::set_transform(const Transform3D &p_transform) {
	if (instance.is_valid()) {
		RenderingServer::get_singleton()->instance_set_transform(instance, p_transform);
		RenderingServer::get_singleton()->instance_set_transform(highlight_instance, p_transform);
	}
}

void Overlay::set_xray(bool p_xray) {
	if (xray == p_xray) {
		return;
	}
	xray = p_xray;
	face_material.unref();
	ensure_materials();
}

void Overlay::update(const PolyMesh &p_mesh, SelectMode p_mode, const Selection &p_selection, const Hover &p_hover) {
	update_highlight(p_mesh, p_mode, p_selection, p_hover);
	if (mesh.is_null()) {
		return;
	}
	mesh->clear_surfaces();
	if (!instance.is_valid() || p_mode == SelectMode::OBJECT) {
		return;
	}
	ensure_materials();

	if (p_mode == SelectMode::FACE) {
		std::vector<int> corners;
		for (int face : p_selection.faces) {
			p_mesh.triangulate_face(face, corners);
		}
		std::vector<Vector3> points;
		points.reserve(corners.size());
		for (int corner : corners) {
			points.push_back(p_mesh.verts[corner]);
		}
		add_surface(mesh, Mesh::PRIMITIVE_TRIANGLES, face_material, points, std::vector<Color>(points.size(), FACE_SELECTED));
	}

	edge_table.update(p_mesh);
	const int edge_count = edge_table.size();
	const int vertex_count = int(p_mesh.verts.size());
	std::vector<char> vertex_selected;
	std::vector<char> edge_selected(edge_count, 0);
	switch (p_mode) {
		case SelectMode::VERTEX:
			vertex_selected.assign(vertex_count, 0);
			for (int vertex : p_selection.verts) {
				if (vertex >= 0 && vertex < vertex_count) {
					vertex_selected[vertex] = 1;
				}
			}
			for (int edge = 0; edge < edge_count; edge++) {
				edge_selected[edge] = vertex_selected[edge_table.first(edge)] && vertex_selected[edge_table.second(edge)];
			}
			break;
		case SelectMode::EDGE:
			for (uint64_t key : p_selection.edges) {
				const int edge = edge_table.find(key);
				if (edge >= 0) {
					edge_selected[edge] = 1;
				}
			}
			break;
		case SelectMode::FACE:
			for (int face : p_selection.faces) {
				for (int corner = edge_table.face_begin(face); corner < edge_table.face_end(face); corner++) {
					edge_selected[edge_table.corner_edge(corner)] = 1;
				}
			}
			break;
		default:
			break;
	}

	std::vector<Vector3> points(size_t(edge_count) * 2);
	std::vector<Color> colors(size_t(edge_count) * 2);
	for (int edge = 0; edge < edge_count; edge++) {
		points[edge * 2] = p_mesh.verts[edge_table.first(edge)];
		points[edge * 2 + 1] = p_mesh.verts[edge_table.second(edge)];
		colors[edge * 2] = colors[edge * 2 + 1] = edge_selected[edge] ? EDGE_SELECTED : EDGE_COLOR;
	}
	add_surface(mesh, Mesh::PRIMITIVE_LINES, line_material, points, colors);

	if (p_mode == SelectMode::VERTEX) {
		colors.resize(vertex_count);
		for (int vertex = 0; vertex < vertex_count; vertex++) {
			colors[vertex] = vertex_selected[vertex] ? VERT_SELECTED : VERT_COLOR;
		}
		add_surface(mesh, Mesh::PRIMITIVE_POINTS, point_material, p_mesh.verts, colors);
	}
}

void Overlay::update_highlight(const PolyMesh &p_mesh, SelectMode p_mode, const Selection &p_selection, const Hover &p_hover) {
	if (highlight_mesh.is_null()) {
		return;
	}
	highlight_mesh->clear_surfaces();
	if (!highlight_instance.is_valid() || p_mode == SelectMode::OBJECT) {
		return;
	}
	ensure_materials();
	const int vertex_count = int(p_mesh.verts.size());

	if (p_mode == SelectMode::FACE && p_hover.face >= 0 && p_hover.face < int(p_mesh.faces.size()) && !p_selection.faces.count(p_hover.face)) {
		std::vector<int> corners;
		p_mesh.triangulate_face(p_hover.face, corners);
		std::vector<Vector3> points;
		for (int corner : corners) {
			points.push_back(p_mesh.verts[corner]);
		}
		add_surface(highlight_mesh, Mesh::PRIMITIVE_TRIANGLES, face_material, points, std::vector<Color>(points.size(), FACE_HOVER));
	}
	if (p_mode == SelectMode::EDGE && p_hover.edge.a >= 0) {
		edge_table.update(p_mesh);
		if (edge_table.find(edge_key(p_hover.edge.a, p_hover.edge.b)) >= 0) {
			const std::vector<Vector3> points = { p_mesh.verts[p_hover.edge.a], p_mesh.verts[p_hover.edge.b] };
			add_surface(highlight_mesh, Mesh::PRIMITIVE_LINES, highlight_line_material, points, std::vector<Color>(2, EDGE_HOVER));
		}
	}
	add_surface(highlight_mesh, Mesh::PRIMITIVE_LINES, highlight_line_material, preview, std::vector<Color>(preview.size(), PREVIEW_COLOR));
	add_surface(highlight_mesh, Mesh::PRIMITIVE_POINTS, highlight_point_material, preview_points, std::vector<Color>(preview_points.size(), PREVIEW_COLOR));
	if (p_mode == SelectMode::VERTEX && p_hover.vert >= 0 && p_hover.vert < vertex_count) {
		add_surface(highlight_mesh, Mesh::PRIMITIVE_POINTS, highlight_point_material, { p_mesh.verts[p_hover.vert] }, { VERT_HOVER });
	}
}

} // namespace em::editor
