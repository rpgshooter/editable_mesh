#include "editable_mesh_editor_plugin.h"

#include <godot_cpp/variant/utility_functions.hpp>

using em::editor::SelectMode;

void EditableMeshEditorPlugin::delete_selection() {
	delete_with(mode == SelectMode::VERTEX ? DELETE_VERTICES : (mode == SelectMode::EDGE ? DELETE_EDGES : DELETE_FACES));
}

void EditableMeshEditorPlugin::delete_with(int p_id) {
	if (data.is_null() || mode == SelectMode::OBJECT) {
		return;
	}
	if (p_id == LIMITED_DISSOLVE) {
		open_value_dialog(VALUE_LIMITED_DISSOLVE);
		return;
	}
	if (selection.is_empty(mode)) {
		show_status("Nothing selected to delete.");
		return;
	}
	const Dictionary before = data->get_snapshot();
	em::PolyMesh &poly = data->edit_poly();
	const std::vector<int> verts = selection.affected_vertices(mode, poly);
	const std::vector<em::ops::EdgeRef> edges = selection.selected_edges(mode, poly);
	const std::vector<int> faces = selection.selected_faces(mode, poly);
	std::vector<int> result;
	String name;
	bool dissolve = false;
	switch (p_id) {
		case DELETE_VERTICES:
			name = "Delete Vertices";
			em::ops::delete_vertices(poly, verts);
			break;
		case DELETE_EDGES:
			if (edges.empty()) {
				show_status("No edges are fully selected.");
				return;
			}
			name = "Delete Edges";
			em::ops::delete_edges(poly, edges);
			break;
		case DELETE_FACES:
		case DELETE_ONLY_FACES:
			if (faces.empty()) {
				show_status("No faces are fully selected.");
				return;
			}
			name = p_id == DELETE_FACES ? "Delete Faces" : "Delete Only Faces";
			if (p_id == DELETE_FACES) {
				em::ops::delete_faces(poly, faces);
			} else {
				em::ops::delete_only_faces(poly, faces);
			}
			break;
		case DISSOLVE_VERTICES:
			name = "Dissolve Vertices";
			dissolve = true;
			result = em::ops::dissolve_vertices(poly, verts);
			break;
		case DISSOLVE_EDGES:
			if (edges.empty()) {
				show_status("No edges are fully selected.");
				return;
			}
			name = "Dissolve Edges";
			dissolve = true;
			result = em::ops::dissolve_edges(poly, edges);
			break;
		case DISSOLVE_FACES:
			if (faces.empty()) {
				show_status("No faces are fully selected.");
				return;
			}
			name = "Dissolve Faces";
			dissolve = true;
			result = em::ops::dissolve_faces(poly, faces);
			break;
		default:
			return;
	}
	if (dissolve) {
		if (result.empty()) {
			data->set_snapshot(before);
			show_status("Nothing could be dissolved there (the region must merge into one simple outline).");
			return;
		}
		selection.set_faces(mode, poly, result);
	} else {
		selection.clear();
	}
	vert_history.clear();
	data->notify_changed();
	commit_snapshot(name, before);
}

void EditableMeshEditorPlugin::merge_with(int p_id) {
	if (data.is_null() || mode == SelectMode::OBJECT) {
		return;
	}
	if (p_id == MERGE_BY_DISTANCE) {
		open_value_dialog(VALUE_MERGE_DISTANCE);
		return;
	}
	const std::vector<int> verts = ordered_selected_verts();
	if (verts.size() < 2) {
		show_status("Select at least two vertices to merge.");
		return;
	}
	const Dictionary before = data->get_snapshot();
	em::ops::MergeMode merge_mode = em::ops::MergeMode::CENTER;
	String name = "Merge at Center";
	switch (p_id) {
		case MERGE_FIRST:
			merge_mode = em::ops::MergeMode::FIRST;
			name = "Merge at First";
			break;
		case MERGE_LAST:
			merge_mode = em::ops::MergeMode::LAST;
			name = "Merge at Last";
			break;
		case MERGE_COLLAPSE:
			merge_mode = em::ops::MergeMode::COLLAPSE;
			name = "Collapse";
			break;
		default:
			break;
	}
	const int removed = em::ops::merge_vertices(data->edit_poly(), verts, merge_mode);
	selection.clear();
	vert_history.clear();
	data->notify_changed();
	commit_snapshot(name, before);
	show_status(vformat("Merged %d vertices.", removed));
}

void EditableMeshEditorPlugin::fill_selection(Camera3D *p_camera) {
	if (data.is_null() || mode == SelectMode::OBJECT) {
		return;
	}
	if (mode == SelectMode::FACE) {
		show_status("Fill works in Vertex or Edge mode: select the vertices or edges to bridge.");
		return;
	}
	const std::vector<int> verts = ordered_selected_verts();
	if (verts.size() < 3) {
		show_status("Select at least three vertices (or two edges) to fill.");
		return;
	}
	EditableMesh *mesh = get_edited();
	const Transform3D global = mesh->get_global_transform();
	const Vector3 facing = global.basis.inverse().xform(p_camera->get_global_transform().basis.get_column(2));
	const Dictionary before = data->get_snapshot();
	em::PolyMesh &poly = data->edit_poly();
	const int face = em::ops::fill_vertices(poly, verts, facing);
	if (face < 0) {
		show_status("Could not fill: that face already exists or the vertices do not form an outline.");
		return;
	}
	if (mode == SelectMode::EDGE) {
		selection.set_faces(SelectMode::EDGE, poly, { face });
	}
	data->notify_changed();
	commit_snapshot("Fill", before);
}

void EditableMeshEditorPlugin::bridge_selection() {
	if (data.is_null() || mode == SelectMode::OBJECT) {
		return;
	}
	const Dictionary before = data->get_snapshot();
	em::PolyMesh &poly = data->edit_poly();
	const std::vector<int> bridge = mode == SelectMode::FACE ? em::ops::bridge_faces(poly, selection.selected_faces(mode, poly)) : em::ops::bridge_edges(poly, selection.selected_edges(mode, poly));
	if (bridge.empty()) {
		show_status(mode == SelectMode::FACE ? "Bridge needs two separate faces or groups of faces." : "Bridge needs two separate rows or loops of open edges.");
		return;
	}
	selection.clear();
	selection.set_faces(mode, poly, bridge);
	vert_history.clear();
	data->notify_changed();
	commit_snapshot("Bridge", before);
}

void EditableMeshEditorPlugin::split_selection() {
	if (data.is_null() || mode == SelectMode::OBJECT) {
		return;
	}
	const std::vector<int> faces = selection.selected_faces(mode, data->get_poly());
	if (faces.empty()) {
		show_status("Split needs fully selected faces.");
		return;
	}
	const Dictionary before = data->get_snapshot();
	em::PolyMesh &poly = data->edit_poly();
	em::ops::split_faces(poly, faces);
	selection.set_faces(mode, poly, faces);
	vert_history.clear();
	data->notify_changed();
	commit_snapshot("Split", before);
}

void EditableMeshEditorPlugin::flip_selection() {
	if (data.is_null()) {
		return;
	}
	const Dictionary before = data->get_snapshot();
	std::vector<int> faces;
	if (mode == SelectMode::FACE && !selection.faces.empty()) {
		faces.assign(selection.faces.begin(), selection.faces.end());
	} else {
		for (int f = 0; f < int(data->get_poly().faces.size()); f++) {
			faces.push_back(f);
		}
	}
	em::ops::flip_faces(data->edit_poly(), faces);
	data->notify_changed();
	commit_snapshot("Flip Normals", before);
}
