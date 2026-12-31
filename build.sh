#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"

podman run --rm \
    --userns=keep-id \
    -v "$PWD":/src \
    -w /src \
    editable-mesh-builder:latest \
    scons godot_cpp_path=./godot-cpp platform=linux "$@"