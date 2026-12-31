#!/usr/bin/env python
import os

godot_cpp_path = ARGUMENTS.get(
    "godot_cpp_path", os.environ.get("GODOT_CPP_PATH", "./godot-cpp")
)

env = SConscript(godot_cpp_path + "/SConstruct", {"api_version": "4.7"})

env.Append(CPPPATH=["src/"])

if not env.get("is_msvc", False):
    env.Append(CXXFLAGS=["-Wall", "-Wextra", "-Wno-unused-parameter"])

sources = Glob("src/*.cpp")
if env["target"] == "editor":
    sources += Glob("src/editor/*.cpp")

addon_bin = "demo/addons/editable_mesh/bin"

if env["platform"] == "macos":
    library = env.SharedLibrary(
        "{}/libeditable_mesh.{}.{}.framework/libeditable_mesh.{}.{}".format(
            addon_bin, env["platform"], env["target"],
            env["platform"], env["target"],
        ),
        source=sources,
    )
else:
    library = env.SharedLibrary(
        "{}/libeditable_mesh{}{}".format(
            addon_bin, env["suffix"], env["SHLIBSUFFIX"]
        ),
        source=sources,
    )

Default(library)
