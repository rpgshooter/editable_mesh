#include "editable_mesh_editor_plugin.h"
#include "plugin_constants.h"

#include <godot_cpp/classes/editor_interface.hpp>

#include <algorithm>

using em::editor::ModalTransform;
using em::editor::EDGE_PICK_RADIUS;
using em::editor::VERTEX_PICK_RADIUS;

void EditableMeshEditorPlugin::begin_knife(Camera3D *p_camera, const Vector2 &p_mouse) {
	modal_before = data->get_snapshot();
	modal_selection_before = selection;
	modal_faces.clear();
	modal_edges.clear();
	modal_op = ModalOp::KNIFE;
	knife = em::ops::Knife();
	selection.clear();
	begin_modal_common({}, ModalTransform::VALUE, p_camera, p_mouse);
	refresh_overlay();
	modal_update(p_camera, p_mouse, false);
}

em::ops::KnifePoint EditableMeshEditorPlugin::pick_knife_point(Camera3D *p_camera, const Vector2 &p_mouse, bool p_middle) {
	ensure_picker();
	const em::PolyMesh &poly = data->get_poly();
	const Transform3D to_local = get_edited()->get_global_transform().affine_inverse();
	const real_t scale = EditorInterface::get_singleton()->get_editor_scale();
	em::ops::KnifePoint point;
	point.vert = picker.pick_vertex(p_camera, p_mouse, VERTEX_PICK_RADIUS * scale, false);
	if (point.vert >= 0) {
		point.position = poly.verts[point.vert];
		return point;
	}
	if (picker.pick_edge(p_camera, p_mouse, EDGE_PICK_RADIUS * scale, false, point.edge)) {
		const Vector3 &a = poly.verts[point.edge.a];
		const Vector3 &b = poly.verts[point.edge.b];
		if (p_middle) {
			point.position = (a + b) * 0.5f;
			return point;
		}
		const Vector3 origin = to_local.xform(p_camera->project_ray_origin(p_mouse));
		const Vector3 direction = to_local.basis.xform(p_camera->project_ray_normal(p_mouse)).normalized();
		const Vector3 along = b - a;
		const Vector3 offset = a - origin;
		const real_t across = along.dot(direction);
		const real_t length = along.length_squared();
		const real_t divisor = length - across * across;
		const real_t t = divisor > length * 1e-6f ? (across * direction.dot(offset) - along.dot(offset)) / divisor : 0.5f;
		point.position = a.lerp(b, std::clamp<real_t>(t, 0.001f, 0.999f));
		return point;
	}
	Vector3 position;
	point.face = picker.pick_face(p_camera, p_mouse, &position);
	point.position = to_local.xform(position);
	return point;
}

void EditableMeshEditorPlugin::refresh_knife_preview(Camera3D *p_camera, const Vector2 &p_mouse, bool p_middle) {
	const em::PolyMesh &poly = data->get_poly();
	knife_point = pick_knife_point(p_camera, p_mouse, p_middle);
	const bool found = knife_point.vert >= 0 || knife_point.edge.a >= 0 || knife_point.face >= 0;
	std::vector<Vector3> points = knife.open_line(poly);
	std::vector<Vector3> segments;
	for (const em::ops::EdgeRef &cut : knife.get_cuts()) {
		segments.push_back(poly.verts[cut.a]);
		segments.push_back(poly.verts[cut.b]);
	}
	if (found) {
		points.push_back(knife_point.position);
	}
	for (size_t i = 0; i + 1 < points.size(); i++) {
		segments.push_back(points[i]);
		segments.push_back(points[i + 1]);
	}
	overlay.set_preview(std::move(segments), std::move(points));
	refresh_highlight();
}

void EditableMeshEditorPlugin::add_knife_point(Camera3D *p_camera, const Vector2 &p_mouse, bool p_ctrl) {
	refresh_knife_preview(p_camera, p_mouse, p_ctrl != snap_enabled);
	if (knife_point.vert < 0 && knife_point.edge.a < 0 && knife_point.face < 0) {
		return;
	}
	const Transform3D to_local = get_edited()->get_global_transform().affine_inverse();
	em::ops::KnifeView view;
	view.orthogonal = p_camera->get_projection() == Camera3D::PROJECTION_ORTHOGONAL;
	view.eye = to_local.xform(p_camera->project_ray_origin(p_mouse));
	view.direction = to_local.basis.xform(p_camera->project_ray_normal(p_mouse)).normalized();
	if (!knife.add_point(data->edit_poly(), knife_point, view)) {
		show_status("The line to this point is not fully visible. Cut in smaller steps.", true);
		return;
	}
	data->notify_changed();
	refresh_knife_preview(p_camera, p_mouse, p_ctrl != snap_enabled);
}

void EditableMeshEditorPlugin::end_knife_line(Camera3D *p_camera, const Vector2 &p_mouse, bool p_ctrl) {
	knife.end_line();
	refresh_knife_preview(p_camera, p_mouse, p_ctrl != snap_enabled);
}

bool EditableMeshEditorPlugin::finish_knife() {
	if (knife.get_cuts().empty()) {
		return false;
	}
	const std::vector<em::ops::EdgeRef> edges = knife.finish(data->edit_poly());
	overlay.set_preview({});
	selection.clear();
	selection.set_edges(edges);
	vert_history.clear();
	mode = SelectMode::EDGE;
	last_element_mode = mode;
	sync_mode_buttons();
	data->notify_changed();
	return true;
}
