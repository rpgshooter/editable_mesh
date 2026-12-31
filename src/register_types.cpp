#include "register_types.h"

#include <gdextension_interface.h>

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/defs.hpp>
#include <godot_cpp/godot.hpp>

#include "editable_mesh.h"
#include "editable_mesh_data.h"

#ifdef TOOLS_ENABLED
#include "editor/editable_mesh_editor_plugin.h"
#include "editor/editable_mesh_ops.h"

#include <godot_cpp/classes/editor_plugin_registration.hpp>
#endif

using namespace godot;

void initialize_editable_mesh_module(ModuleInitializationLevel p_level) {
	if (p_level == MODULE_INITIALIZATION_LEVEL_SCENE) {
		GDREGISTER_CLASS(EditableMeshData);
		GDREGISTER_CLASS(EditableMesh);
#ifdef TOOLS_ENABLED
		GDREGISTER_ABSTRACT_CLASS(EditableMeshOps);
#endif
	}
#ifdef TOOLS_ENABLED
	if (p_level == MODULE_INITIALIZATION_LEVEL_EDITOR) {
		GDREGISTER_INTERNAL_CLASS(EditableMeshContextMenu);
		GDREGISTER_INTERNAL_CLASS(EditableMeshEditorPlugin);
		EditorPlugins::add_by_type<EditableMeshEditorPlugin>();
	}
#endif
}

void uninitialize_editable_mesh_module(ModuleInitializationLevel p_level) {
#ifdef TOOLS_ENABLED
	if (p_level == MODULE_INITIALIZATION_LEVEL_EDITOR) {
		EditorPlugins::remove_by_type<EditableMeshEditorPlugin>();
	}
#endif
}

extern "C" {
GDExtensionBool GDE_EXPORT editable_mesh_library_init(
		GDExtensionInterfaceGetProcAddress p_get_proc_address,
		const GDExtensionClassLibraryPtr p_library,
		GDExtensionInitialization *r_initialization) {
	godot::GDExtensionBinding::InitObject init_obj(p_get_proc_address, p_library, r_initialization);

	init_obj.register_initializer(initialize_editable_mesh_module);
	init_obj.register_terminator(uninitialize_editable_mesh_module);
	init_obj.set_minimum_library_initialization_level(MODULE_INITIALIZATION_LEVEL_SCENE);

	return init_obj.init();
}
}
