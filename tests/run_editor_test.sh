#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."

godot="${1:?usage: $0 /path/to/godot}"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

cp -r demo "$work/demo"
rm -rf "$work/demo/.godot"
mkdir -p "$work/demo/addons/editable_mesh_editor_test"
cp tests/editor_test/plugin.gd "$work/demo/addons/editable_mesh_editor_test/plugin.gd"
cat > "$work/demo/addons/editable_mesh_editor_test/plugin.cfg" <<'EOF'
[plugin]
name="EditableMesh editor test"
description="Drives the editor plugin through viewport input."
author=""
version="1"
script="plugin.gd"
EOF
printf '\n[editor_plugins]\n\nenabled=PackedStringArray("res://addons/editable_mesh_editor_test/plugin.cfg")\n' >> "$work/demo/project.godot"

"$godot" --headless --path "$work/demo" --import > /dev/null 2>&1 || true
"$godot" --headless --editor --path "$work/demo" 2>&1 | grep -vE '^\s+at: |^\[ *[0-9]+% \]|DONE|^\s*$'
exit "${PIPESTATUS[0]}"
