#include "editable_mesh_editor_plugin.h"
#include "plugin_constants.h"

#include <godot_cpp/classes/editor_interface.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <algorithm>

using em::editor::SelectMode;
using em::editor::EDGE_PICK_RADIUS;

std::vector<int> EditableMeshEditorPlugin::ordered_selected_verts() const {
	std::vector<int> verts = selection.affected_vertices(mode, data->get_poly());
	if (mode != SelectMode::VERTEX) {
		return verts;
	}
	std::vector<int> ordered;
	std::set<int> remaining(verts.begin(), verts.end());
	for (int v : vert_history) {
		if (remaining.erase(v)) {
			ordered.push_back(v);
		}
	}
	ordered.insert(ordered.end(), remaining.begin(), remaining.end());
	return ordered;
}

void EditableMeshEditorPlugin::track_vertex(int p_vert, bool p_selected) {
	vert_history.erase(std::remove(vert_history.begin(), vert_history.end(), p_vert), vert_history.end());
	if (p_selected) {
		vert_history.push_back(p_vert);
	}
}

void EditableMeshEditorPlugin::select_action(int p_id) {
	if (data.is_null() || mode == SelectMode::OBJECT) {
		return;
	}
	const em::PolyMesh &poly = data->get_poly();
	switch (p_id) {
		case SELECT_ALL:
			selection.select_all(mode, poly);
			break;
		case SELECT_NONE:
			selection.clear();
			vert_history.clear();
			break;
		case SELECT_INVERT:
			selection.invert(mode, poly);
			break;
		case SELECT_LINKED:
			selection.select_linked(mode, poly, {}, false);
			break;
		case SELECT_MORE:
			selection.grow(mode, poly);
			break;
		case SELECT_LESS:
			selection.shrink(mode, poly);
			break;
		case SELECT_BOUNDARY: {
			const std::vector<int> faces = selection.selected_faces(mode, poly);
			const std::vector<em::ops::EdgeRef> edges = em::ops::boundary_edges(poly, faces);
			selection.clear();
			selection.set_edges(edges);
			if (mode != SelectMode::EDGE) {
				mode = SelectMode::EDGE;
				last_element_mode = mode;
				sync_mode_buttons();
			}
			show_status(faces.empty() ? vformat("%d open edges selected.", int(edges.size())) : vformat("%d boundary edges selected.", int(edges.size())));
			break;
		}
		case SELECT_NON_MANIFOLD: {
			const std::vector<em::ops::EdgeRef> edges = em::ops::non_manifold_edges(poly);
			selection.clear();
			selection.set_edges(edges);
			if (mode != SelectMode::EDGE) {
				mode = SelectMode::EDGE;
				last_element_mode = mode;
				sync_mode_buttons();
			}
			show_status(vformat("%d non-manifold edges selected.", int(edges.size())));
			break;
		}
		default:
			return;
	}
	refresh_overlay();
}

void EditableMeshEditorPlugin::loop_select(Camera3D *p_camera, const Vector2 &p_mouse, bool p_ring, bool p_extend) {
	if (data.is_null() || mode == SelectMode::OBJECT) {
		return;
	}
	ensure_picker();
	const em::PolyMesh &poly = data->get_poly();
	const real_t scale = EditorInterface::get_singleton()->get_editor_scale();
	em::ops::EdgeRef edge;
	bool found = false;
	if (mode == SelectMode::FACE) {
		const int f = picker.pick_face(p_camera, p_mouse);
		found = f >= 0 && picker.nearest_face_edge(p_camera, p_mouse, f, edge);
	} else {
		found = picker.pick_edge(p_camera, p_mouse, EDGE_PICK_RADIUS * 2 * scale, xray, edge);
	}
	if (!p_extend) {
		selection.clear();
		vert_history.clear();
	}
	if (found) {
		if (mode == SelectMode::FACE) {
			std::vector<int> faces;
			em::editor::edge_ring(poly, edge, &faces);
			selection.faces.insert(faces.begin(), faces.end());
		} else {
			const std::vector<em::ops::EdgeRef> edges = p_ring ? em::editor::edge_ring(poly, edge) : em::editor::edge_loop(poly, edge);
			for (const em::ops::EdgeRef &e : edges) {
				if (mode == SelectMode::EDGE) {
					selection.edges.insert(em::edge_key(e.a, e.b));
				} else {
					selection.verts.insert(e.a);
					selection.verts.insert(e.b);
				}
			}
		}
	}
	refresh_overlay();
}

void EditableMeshEditorPlugin::select_linked_under_cursor(Camera3D *p_camera, const Vector2 &p_mouse, bool p_extend) {
	if (data.is_null() || mode == SelectMode::OBJECT) {
		return;
	}
	update_hover(p_camera, p_mouse);
	const em::PolyMesh &poly = data->get_poly();
	std::vector<int> seeds;
	if (mode == SelectMode::VERTEX && hover.vert >= 0) {
		seeds = { hover.vert };
	} else if (mode == SelectMode::EDGE && hover.edge.a >= 0) {
		seeds = { hover.edge.a, hover.edge.b };
	} else if (mode == SelectMode::FACE && hover.face >= 0) {
		seeds = poly.faces[hover.face].verts;
	}
	if (seeds.empty()) {
		if (selection.is_empty(mode)) {
			show_status("Hover a mesh element (or select one) to pick what Linked grows from.");
			return;
		}
		selection.select_linked(mode, poly, {}, false);
	} else {
		selection.select_linked(mode, poly, seeds, p_extend);
	}
	refresh_overlay();
}

void EditableMeshEditorPlugin::toggle_select_all() {
	if (selection.is_empty(mode)) {
		selection.select_all(mode, data->get_poly());
	} else {
		selection.clear();
	}
	refresh_overlay();
}
