# Building

You need SCons and a C++17 compiler.

```sh
git submodule update --init
scons godot_cpp_path=./godot-cpp platform=linux target=editor
```

For Windows use `platform=windows`. Exported games need `target=template_debug` and `target=template_release` too.

`build.sh` does the same thing in a Podman container made from the `Containerfile`:

```sh
podman build -t editable-mesh-builder .
./build.sh target=editor
```
