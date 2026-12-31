# Scripting

The tools are static functions in `EditableMeshOps`. The first argument is always the mesh data.

```gdscript
@tool
extends EditorScript

func _run() -> void:
	var data := EditableMeshData.new()
	EditableMeshOps.create_cube(data, Vector3(2, 1, 2), 0)
	EditableMeshOps.bevel_edges(data, data.get_edges(), 0.1, 3)

	var node := EditableMesh.new()
	node.mesh_data = data
	get_scene().add_child(node)
	node.owner = get_scene()
```

`EditableMeshOps` only exists in the editor. Exported games can show the meshes but not edit them.
