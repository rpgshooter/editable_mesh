![EditableMesh](docs/images/editable_mesh.jpg)

# EditableMesh
Edit meshes in the Godot 4 editor.


## Features
* GDExtension written in C++, works with the official Godot 4.7+ builds
* Vertex, edge and face editing in the 3D view. Most shortcuts are the same as in Blender
* Extrude, inset, bevel, loop cut, knife, bridge, fill, merge, split, dissolve
* Cube, plane, cylinder, sphere, ramp, stairs, arch and door frame shapes
* Mirror, grid snapping and vertex merging
* Materials and texture offsets per face
* Prototype grid materials with a 1 m grid
* Converts MeshInstance3D nodes, bakes back to meshes or collision
* Usable from [editor scripts](docs/scripting.md)

No UV editing yet. Faces are box mapped, and you can move, rotate and scale the texture on each face.


## Getting Started

1. [Install it](docs/installation.md).

2. Add an EditableMesh node and choose a shape from the Primitive menu.

3. Press `3` for face mode, click a face and press `E` to extrude it.

4. The rest of the tools and keys are in [Modeling](docs/modeling.md). `showcase.tscn` in the [demo project](demo) has some example meshes.


## Building

See [Building](docs/building.md). Linux and Windows are supported. macOS is untested.


## License

[MIT](LICENSE)
