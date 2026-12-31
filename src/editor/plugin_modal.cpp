#include "editable_mesh_editor_plugin.h"
#include "plugin_constants.h"

#include <godot_cpp/classes/editor_interface.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <algorithm>
#include <cmath>

using em::editor::ModalTransform;
using em::editor::SelectMode;
using em::editor::EDGE_PICK_RADIUS;

namespace {

Vector3 average(const std::vector<Vector3> &p_points) {
	Vector3 sum;
	for (const Vector3 &p : p_points) {
		sum += p;
	}
	return p_points.empty() ? sum : sum / real_t(p_points.size());
}

} // namespace

bool EditableMeshEditorPlugin::begin_modal_common(const std::vector<int> &p_verts, ModalTransform::Kind p_kind, Camera3D *p_camera, const Vector2 &p_mouse) {
	EditableMesh *mesh = get_edited();
	const em::PolyMesh &poly = data->get_poly();
	modal_verts = p_verts;
	modal_original.clear();
	for (int v : modal_verts) {
		modal_original.push_back(poly.verts[v]);
	}
	if (modal_verts.empty() && p_kind != ModalTransform::VALUE) {
		return false;
	}
	const Transform3D global = mesh->get_global_transform();
	Vector3 pivot = global.xform(average(modal_original));
	if (p_kind == ModalTransform::VALUE && modal_verts.empty()) {
		std::vector<Vector3> points;
		for (int f : modal_faces) {
			points.push_back(poly.face_center(f));
		}
		for (const em::ops::EdgeRef &edge : modal_edges) {
			points.push_back((poly.verts[edge.a] + poly.verts[edge.b]) * 0.5f);
		}
		pivot = global.xform(average(points));
	}
	modal.begin(p_kind, p_camera, p_mouse, pivot, global.basis);
	modal.set_snap_steps(snap_grid, snap_angle, snap_scale);
	real_t nearest = 1e30f;
	for (const Vector3 &local : modal_original) {
		const Vector3 world = global.xform(local);
		if (p_camera->is_position_behind(world)) {
			continue;
		}
		const real_t distance = p_camera->unproject_position(world).distance_squared_to(p_mouse);
		if (distance < nearest) {
			nearest = distance;
			modal.set_anchor(world);
		}
	}
	hover = em::editor::Hover();
	if (p_kind != ModalTransform::VALUE) {
		begin_auto_merge();
	}
	update_overlays();
	return true;
}

void EditableMeshEditorPlugin::begin_transform(ModalTransform::Kind p_kind, Camera3D *p_camera, const Vector2 &p_mouse) {
	const std::vector<int> verts = selection.affected_vertices(mode, data->get_poly());
	if (verts.empty()) {
		show_status("Select something to transform first.");
		return;
	}
	modal_before = data->get_snapshot();
	modal_selection_before = selection;
	modal_op = ModalOp::TRANSFORM;
	modal_faces.clear();
	modal_edges.clear();
	begin_modal_common(verts, p_kind, p_camera, p_mouse);
}

void EditableMeshEditorPlugin::begin_extrude(Camera3D *p_camera, const Vector2 &p_mouse) {
	EditableMesh *mesh = get_edited();
	const Transform3D global = mesh->get_global_transform();
	modal_before = data->get_snapshot();
	modal_selection_before = selection;
	modal_faces.clear();
	modal_edges.clear();

	if (mode == SelectMode::FACE) {
		if (selection.faces.empty()) {
			show_status("Select faces to extrude.");
			return;
		}
		const std::vector<int> faces(selection.faces.begin(), selection.faces.end());
		Vector3 normal;
		for (int f : faces) {
			normal += data->get_poly().face_area_normal(f);
		}
		std::vector<int> moved;
		em::ops::extrude_faces(data->edit_poly(), faces, 0, &moved);
		data->notify_changed();
		modal_op = ModalOp::EXTRUDE;
		begin_modal_common(moved, ModalTransform::TRANSLATE, p_camera, p_mouse);
		modal.set_custom_axis(global.basis.xform(normal));
		return;
	}
	if (mode == SelectMode::EDGE) {
		std::vector<int> new_verts;
		const std::vector<em::ops::EdgeRef> result = em::ops::extrude_edges(data->edit_poly(), selection.edge_refs(), Vector3(), &new_verts);
		if (result.empty()) {
			show_status("Only open boundary edges (used by one face) can be extruded.");
			return;
		}
		data->notify_changed();
		selection.set_edges(result);
		modal_op = ModalOp::EXTRUDE;
		begin_modal_common(new_verts, ModalTransform::TRANSLATE, p_camera, p_mouse);
		return;
	}
	show_status("Extrude works in Face or Edge mode.");
}

void EditableMeshEditorPlugin::begin_inset(Camera3D *p_camera, const Vector2 &p_mouse) {
	if (mode != SelectMode::FACE || selection.faces.empty()) {
		show_status("Inset needs faces selected in Face mode.");
		return;
	}
	modal_before = data->get_snapshot();
	modal_selection_before = selection;
	modal_base = data->get_poly();
	modal_faces.assign(selection.faces.begin(), selection.faces.end());
	modal_edges.clear();
	modal_op = ModalOp::INSET;
	begin_modal_common({}, ModalTransform::VALUE, p_camera, p_mouse);
	modal.set_value_label("Inset");
}

void EditableMeshEditorPlugin::begin_loop_cut(Camera3D *p_camera, const Vector2 &p_mouse) {
	modal_before = data->get_snapshot();
	modal_selection_before = selection;
	modal_base = data->get_poly();
	modal_faces.clear();
	modal_edges.clear();
	modal_op = ModalOp::LOOP_CUT;
	loop_cut_picking = true;
	loop_cut_has_ring = false;
	preview_key = UINT64_MAX;
	preview_cuts = 0;
	begin_modal_common({}, ModalTransform::VALUE, p_camera, p_mouse);
	modal_update(p_camera, p_mouse, false);
}

void EditableMeshEditorPlugin::refresh_loop_cut_preview(Camera3D *p_camera, const Vector2 &p_mouse) {
	ensure_picker();
	em::ops::EdgeRef edge;
	const bool found = picker.pick_edge(p_camera, p_mouse, EDGE_PICK_RADIUS * EditorInterface::get_singleton()->get_editor_scale(), xray, edge);
	const uint64_t key = found ? em::edge_key(edge.a, edge.b) : UINT64_MAX;
	if (key == preview_key && loop_cuts == preview_cuts) {
		return;
	}
	preview_key = key;
	preview_cuts = loop_cuts;
	std::vector<Vector3> segments;
	if (found) {
		em::PolyMesh copy = modal_base;
		for (const em::ops::EdgeRef &cut : em::ops::loop_cut(copy, edge, loop_cuts, 0)) {
			segments.push_back(copy.verts[cut.a]);
			segments.push_back(copy.verts[cut.b]);
		}
	}
	loop_cut_has_ring = !segments.empty();
	if (loop_cut_has_ring) {
		loop_cut_edge = edge;
	}
	overlay.set_preview(std::move(segments));
	refresh_highlight();
}

void EditableMeshEditorPlugin::start_loop_cut_slide(Camera3D *p_camera, const Vector2 &p_mouse, bool p_ctrl) {
	if (!loop_cut_has_ring) {
		return;
	}
	loop_cut_picking = false;
	overlay.set_preview({});
	modal_start_mouse = p_mouse;
	begin_modal_common({}, ModalTransform::VALUE, p_camera, p_mouse);
	modal_update(p_camera, p_mouse, p_ctrl);
}

void EditableMeshEditorPlugin::confirm_centered_loop_cut() {
	em::PolyMesh &poly = data->edit_poly();
	poly = modal_base;
	em::ops::loop_cut(poly, loop_cut_edge, loop_cuts, 0);
	data->notify_changed();
	modal.set_display_value(0);
	modal_confirm();
}

real_t EditableMeshEditorPlugin::loop_cut_slide(Camera3D *p_camera, const Vector2 &p_mouse, bool p_snap) const {
	real_t typed = 0;
	if (modal.numeric_value(typed)) {
		return std::clamp<real_t>(typed, -0.95f, 0.95f);
	}
	const Transform3D global = get_edited()->get_global_transform();
	const Vector2 a = p_camera->unproject_position(global.xform(modal_base.verts[loop_cut_edge.a]));
	const Vector2 b = p_camera->unproject_position(global.xform(modal_base.verts[loop_cut_edge.b]));
	const real_t length = a.distance_to(b);
	if (length < 1.0f) {
		return 0;
	}
	real_t slide = (p_mouse - modal_start_mouse).dot((b - a) / length) * 2.0f / length;
	if (p_snap) {
		slide = std::round(slide * 10.0f) / 10.0f;
	}
	return std::clamp<real_t>(slide, -0.95f, 0.95f);
}

void EditableMeshEditorPlugin::begin_bevel(Camera3D *p_camera, const Vector2 &p_mouse) {
	if (mode == SelectMode::FACE || selection.is_empty(mode)) {
		show_status("Select edges or vertices to bevel.");
		return;
	}
	modal_before = data->get_snapshot();
	modal_selection_before = selection;
	modal_base = data->get_poly();
	modal_faces.clear();
	modal_edges.clear();
	std::vector<int> verts;
	if (mode == SelectMode::VERTEX) {
		verts.assign(selection.verts.begin(), selection.verts.end());
	} else {
		modal_edges = selection.edge_refs();
	}
	modal_op = ModalOp::BEVEL;
	begin_modal_common(verts, ModalTransform::VALUE, p_camera, p_mouse);
	refresh_value_label();
}

void EditableMeshEditorPlugin::begin_duplicate(Camera3D *p_camera, const Vector2 &p_mouse) {
	if (data.is_null() || mode == SelectMode::OBJECT) {
		return;
	}
	em::PolyMesh &poly = data->edit_poly();
	const std::vector<int> faces = selection.selected_faces(mode, poly);
	std::vector<int> loose;
	if (mode == SelectMode::VERTEX) {
		std::set<int> in_faces;
		for (int f : faces) {
			in_faces.insert(poly.faces[f].verts.begin(), poly.faces[f].verts.end());
		}
		for (int v : selection.verts) {
			if (!in_faces.count(v)) {
				loose.push_back(v);
			}
		}
	}
	if (faces.empty() && loose.empty()) {
		show_status("Select faces (or vertices) to duplicate.");
		return;
	}
	modal_before = data->get_snapshot();
	modal_selection_before = selection;
	modal_faces.clear();
	modal_edges.clear();
	std::vector<int> new_verts;
	const std::vector<int> new_faces = em::ops::duplicate_faces(poly, faces, loose, &new_verts);
	if (mode == SelectMode::VERTEX) {
		selection.clear();
		selection.verts.insert(new_verts.begin(), new_verts.end());
	} else {
		selection.set_faces(mode, poly, new_faces);
	}
	vert_history.clear();
	data->notify_changed();
	modal_op = ModalOp::DUPLICATE;
	begin_modal_common(new_verts, ModalTransform::TRANSLATE, p_camera, p_mouse);
}

void EditableMeshEditorPlugin::modal_update(Camera3D *p_camera, const Vector2 &p_mouse, bool p_ctrl) {
	const bool p_snap = p_ctrl != snap_enabled;
	EditableMesh *mesh = get_edited();
	if (!mesh || data.is_null()) {
		return;
	}
	modal.update(p_camera, p_mouse, p_snap);
	refresh_value_label();
	if (modal_op == ModalOp::KNIFE) {
		refresh_knife_preview(p_camera, p_mouse, p_snap);
		return;
	}
	if (auto_merge) {
		snap_to_vertex(p_camera);
	}
	if (modal_op == ModalOp::LOOP_CUT && loop_cut_picking) {
		refresh_loop_cut_preview(p_camera, p_mouse);
		update_overlays();
		return;
	}
	em::PolyMesh &poly = data->edit_poly();

	switch (modal_op) {
		case ModalOp::TRANSFORM:
		case ModalOp::EXTRUDE:
		case ModalOp::DUPLICATE: {
			const Transform3D global = mesh->get_global_transform();
			const Transform3D local = global.affine_inverse() * modal.get_transform() * global;
			for (size_t i = 0; i < modal_verts.size(); i++) {
				poly.verts[modal_verts[i]] = local.xform(modal_original[i]);
			}
			break;
		}
		case ModalOp::INSET:
			poly = modal_base;
			if (modal.get_value() > 0) {
				em::ops::inset_faces(poly, modal_faces, modal.get_value() / mesh->get_global_transform().basis.get_scale().x, 0, inset_individual);
			}
			break;
		case ModalOp::LOOP_CUT: {
			const real_t slide = loop_cut_slide(p_camera, p_mouse, p_snap);
			modal.set_display_value(slide);
			poly = modal_base;
			em::ops::loop_cut(poly, loop_cut_edge, loop_cuts, slide);
			break;
		}
		case ModalOp::BEVEL:
			poly = modal_base;
			if (modal.get_value() > 0) {
				const real_t width = modal.get_value() / mesh->get_global_transform().basis.get_scale().x;
				if (mode == SelectMode::VERTEX) {
					em::ops::bevel_vertices(poly, modal_verts, width, bevel_segments);
				} else {
					em::ops::bevel_edges(poly, modal_edges, width, bevel_segments);
				}
			}
			break;
		case ModalOp::KNIFE:
			break;
	}
	data->notify_changed();
	update_overlays();
}

int *EditableMeshEditorPlugin::modal_steps() {
	if (modal_op == ModalOp::BEVEL) {
		return &bevel_segments;
	}
	return modal_op == ModalOp::LOOP_CUT ? &loop_cuts : nullptr;
}

void EditableMeshEditorPlugin::refresh_value_label() {
	if (modal_op == ModalOp::INSET) {
		modal.set_value_label(inset_individual ? "Inset Each" : "Inset");
	} else if (modal_op == ModalOp::BEVEL) {
		modal.set_value_label(bevel_segments == 1 ? String("Bevel") : vformat("Bevel (%d)", bevel_segments));
	} else if (modal_op == ModalOp::LOOP_CUT) {
		modal.set_value_label(vformat("Loop Cut (%d)", loop_cuts));
	}
}

void EditableMeshEditorPlugin::modal_confirm() {
	if (!modal.is_active()) {
		return;
	}
	const ModalOp op = modal_op;
	real_t value = modal.get_value();
	if ((op == ModalOp::INSET || op == ModalOp::BEVEL) && value <= 0) {
		modal_cancel();
		return;
	}
	if (op == ModalOp::EXTRUDE && modal.get_transform().origin.length_squared() < 1e-10) {
		modal_cancel();
		show_status("Extrude cancelled: no movement.");
		return;
	}
	if (op == ModalOp::KNIFE && !finish_knife()) {
		modal_cancel();
		return;
	}
	modal.end();

	String name;
	switch (op) {
		case ModalOp::KNIFE:
			name = "Knife";
			break;
		case ModalOp::TRANSFORM:
			name = "Transform Mesh Elements";
			break;
		case ModalOp::EXTRUDE:
			name = "Extrude";
			break;
		case ModalOp::DUPLICATE:
			name = "Duplicate";
			break;
		case ModalOp::INSET:
			name = "Inset Faces";
			break;
		case ModalOp::LOOP_CUT: {
			name = "Loop Cut";
			em::PolyMesh poly = modal_base;
			selection.clear();
			selection.set_edges(em::ops::loop_cut(poly, loop_cut_edge, loop_cuts, modal.get_value()));
			mode = SelectMode::EDGE;
			last_element_mode = mode;
			sync_mode_buttons();
			break;
		}
		case ModalOp::BEVEL: {
			em::PolyMesh poly = modal_base;
			int skipped = 0;
			const real_t width = value / get_edited()->get_global_transform().basis.get_scale().x;
			selection.clear();
			vert_history.clear();
			if (mode == SelectMode::VERTEX) {
				name = "Bevel Vertices";
				const std::vector<int> corners = em::ops::bevel_vertices(poly, modal_verts, width, bevel_segments, &skipped);
				selection.verts.insert(corners.begin(), corners.end());
				if (skipped > 0) {
					show_status(vformat("Skipped %d loose or non-manifold vertices.", skipped));
				}
				break;
			}
			name = "Bevel Edges";
			const std::vector<int> chamfers = em::ops::bevel_edges(poly, modal_edges, width, bevel_segments, &skipped);
			for (int f : chamfers) {
				const std::vector<int> &loop = poly.faces[f].verts;
				for (size_t i = 0; i < loop.size(); i++) {
					selection.edges.insert(em::edge_key(loop[i], loop[(i + 1) % loop.size()]));
				}
			}
			if (skipped > 0) {
				show_status(vformat("Skipped %d edge(s) touching open or non-manifold geometry.", skipped));
			}
			break;
		}
	}
	if (auto_merge && (op == ModalOp::TRANSFORM || op == ModalOp::EXTRUDE || op == ModalOp::DUPLICATE)) {
		const int merged = finish_auto_merge();
		if (merged > 0) {
			show_status(vformat("Merged %d vertices.", merged));
		}
	}
	commit_snapshot(name, modal_before);
	selection.validate(data->get_poly());
	refresh_overlay();
}

void EditableMeshEditorPlugin::modal_cancel() {
	if (!modal.is_active()) {
		return;
	}
	modal.end();
	loop_cut_picking = false;
	overlay.set_preview({});
	if (data.is_valid()) {
		data->set_snapshot(modal_before);
	}
	selection = modal_selection_before;
	refresh_overlay();
}
