#!/bin/bash
# Build the Vulkan shader emitter (XenosRecomp, the game's shader translator) for Linux.
#
#   scripts/linux/build_shader_tools.sh
#
# Fetches the pinned reblue-XenosRecomp source with the port's patches and its fmt/xxHash dependencies into
# .tools/xenosrecomp (tools/shaders/fetch_xenosrecomp.py; needs git and network once), then builds
# tools/shaders/xenosrecomp into .tools/xenosrecomp/build-linux/XenosRecompCorpus. Needs cmake, ninja and clang++
# (or set CXX). The Vulkan patch 0011 is part of the patch set, so the tree is the Vulkan emitter tree
# (tools/shaders/prepare_vulkan_emitter.py checks the same markers).
# DXC is not built here: use a Linux DXC with SPIR-V support (dxc + libdxcompiler.so).
set -eu
ROOT="$(cd "$(dirname "$(readlink -f "$0")")/../.." && pwd)"
PYTHON="${PYTHON:-python3}"
"$PYTHON" "$ROOT/tools/shaders/fetch_xenosrecomp.py"
"$PYTHON" - "$ROOT" <<'EOF'
import sys
from pathlib import Path
root = Path(sys.argv[1])
sys.path.insert(0, str(root / "tools/shaders"))
import prepare_vulkan_emitter as p
if not p.has_buffer_abi(root / ".tools/xenosrecomp/src/XenosRecomp"):
    sys.exit("the fetched emitter source lacks the Vulkan buffer ABI (patch 0011)")
EOF
cmake -S "$ROOT/tools/shaders/xenosrecomp" -B "$ROOT/.tools/xenosrecomp/build-linux" -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER="${CXX:-clang++}" -DXR_ROOT="$ROOT/.tools/xenosrecomp" \
  -DBUILD_TESTING=OFF
cmake --build "$ROOT/.tools/xenosrecomp/build-linux" --parallel "${JOBS:-4}"
echo "emitter: $ROOT/.tools/xenosrecomp/build-linux/XenosRecompCorpus"
echo "header:  $ROOT/.tools/xenosrecomp/src/XenosRecomp/shader_common.h"
