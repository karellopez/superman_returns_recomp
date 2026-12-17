#!/bin/bash
# Make the Vulkan shader library (superman_returns_vulkan.srvk) of a play folder from the player's own game files,
# with the play folder's own shader tools (its emitter, shader_common.h and DXC).
#
#   scripts/linux/build_shader_library.sh <play folder> <game folder>
#
# 1. tools/shaders/extract_shaders.py finds the shader containers in the game's DATA/*.AST (needs the Python
#    module xxhash). Containers the game created while running and that the play folder had to translate at run
#    time (shader_cache/vulkan/runtime_requests/*/shader.*.bin) are added, so they are ready the next time too.
# 2. tools/shaders/make_vulkan_preshaders.py translates and compiles every container (emitter -> HLSL -> DXC ->
#    SPIR-V) into the library next to the program. Shaders that are still missing are made at run time.
# Nothing is written outside the play folder except a temporary work folder (removed at the end).
set -eu
ROOT="$(cd "$(dirname "$(readlink -f "$0")")/../.." && pwd)"
PYTHON="${PYTHON:-python3}"
play="$(cd "${1:?play folder}" && pwd)"; game="$(cd "${2:?game folder}" && pwd)"
tools="$play/shader_tools"
for f in vulkan/sr_xenosrecomp vulkan/shader_common.h dxc; do
  [ -e "$tools/$f" ] || { echo "missing $tools/$f (scripts/linux/make_play_folder.sh)" >&2; exit 2; }
done
"$PYTHON" -c "import xxhash" 2>/dev/null || {
  echo "the Python module xxhash is missing (python3-xxhash or pip install --user xxhash)" >&2; exit 2; }
work="$(mktemp -d "$play/.shader-library-XXXXXX")"
trap 'rm -rf "$work"' EXIT
"$PYTHON" "$ROOT/tools/shaders/extract_shaders.py" --game "$game" --out "$work/corpus" --no-xex
added=0
for c in "$play"/shader_cache/vulkan/runtime_requests/*/shader.vs.bin "$play"/shader_cache/vulkan/runtime_requests/*/shader.ps.bin; do
  [ -f "$c" ] || continue
  stage="${c##*/shader.}"; stage="${stage%.bin}"
  name="$(sha256sum "$c" | cut -c1-16).$stage.bin"
  if ! "$PYTHON" - "$work/corpus/raw" "$c" <<'EOF'
import sys
from pathlib import Path
data = Path(sys.argv[2]).read_bytes()
sys.exit(0 if any(p.read_bytes() == data for p in Path(sys.argv[1]).glob("*.bin")) else 1)
EOF
  then cp "$c" "$work/corpus/raw/$name"; added=$((added + 1)); fi
done
echo "runtime containers added: $added"
start=$SECONDS
"$PYTHON" "$ROOT/tools/shaders/make_vulkan_preshaders.py" --corpus "$work/corpus/raw" --cache "$work/cache" \
  --out "$work/superman_returns_vulkan.srvk" --emitter "$tools/vulkan/sr_xenosrecomp" \
  --common "$tools/vulkan/shader_common.h" --dxc "$tools/dxc" --jobs "${JOBS:-4}" ||
  echo "some shaders failed (see the report): the game makes them at run time"
[ -f "$work/superman_returns_vulkan.srvk" ] || { echo "no library was written" >&2; exit 1; }
install -m 644 "$work/superman_returns_vulkan.srvk" "$play/superman_returns_vulkan.srvk"
install -m 644 "$work/superman_returns_vulkan.report.json" "$play/superman_returns_vulkan.report.json"
echo "library: $play/superman_returns_vulkan.srvk ($(ls "$work/corpus/raw" | wc -l) containers, made in $((SECONDS - start)) s)"
