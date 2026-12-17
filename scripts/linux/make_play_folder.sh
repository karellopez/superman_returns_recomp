#!/bin/bash
# Put a Linux build of the game together with everything it needs at run time into one folder.
#
#   scripts/linux/make_play_folder.sh --build <build dir> --sdk <ReXGlue linux-amd64 dir> \
#       --emitter <XenosRecompCorpus> --common <shader_common.h> --dxc <DXC dir> --game-data <game dir> --out <folder>
#
#   --build      a Linux build with SR_NATIVE=RENDERER SR_VULKAN_GAME=ON (the program superman_returns)
#   --sdk        the ReXGlue SDK the build used (lib/librexruntime.so is copied next to the program, which finds it
#                through its RUNPATH $ORIGIN)
#   --emitter / --common   the Vulkan shader emitter and its header (scripts/linux/build_shader_tools.sh)
#   --dxc        a Linux DXC with SPIR-V support: <dir>/bin/dxc-linux or <dir>/bin/dxc and <dir>/lib/libdxcompiler.so
#                (+ libdxil.so); copied to shader_tools/dxc-linux/ with the same bin/ lib/ layout
#   --game-data  the folder with default.xex and DATA/ (only read; written into the start script as its default)
#
# The folder gets: superman_returns, librexruntime.so, shader_tools/ (runtime_vulkan_shader.py and its modules,
# sr_xenosrecomp, shader_common.h, dxc -> dxc-linux/bin/...), play-superman.sh, play-superman-16x9.sh, empty
# logs/ and userdata/ (saves). Then scripts/linux/build_shader_library.sh makes superman_returns_vulkan.srvk with
# these same tools. Nothing of the game is copied.
set -eu
ROOT="$(cd "$(dirname "$(readlink -f "$0")")/../.." && pwd)"
build= sdk= emitter= common= dxc= data= out=
while [ $# -gt 0 ]; do
  case "$1" in
    --build) build=$2 ;; --sdk) sdk=$2 ;; --emitter) emitter=$2 ;; --common) common=$2 ;;
    --dxc) dxc=$2 ;; --game-data) data=$2 ;; --out) out=$2 ;;
    *) echo "unknown argument $1" >&2; exit 2 ;;
  esac
  shift 2
done
for v in build sdk emitter common dxc data out; do [ -n "${!v}" ] || { echo "--${v/data/game-data} is missing" >&2; exit 2; }; done
[ -x "$build/superman_returns" ] || { echo "no program in $build" >&2; exit 2; }
[ -f "$sdk/lib/librexruntime.so" ] || { echo "no lib/librexruntime.so in $sdk" >&2; exit 2; }
dxc_bin="$dxc/bin/dxc-linux"; [ -x "$dxc_bin" ] || dxc_bin="$dxc/bin/dxc"
[ -x "$dxc_bin" ] && [ -f "$dxc/lib/libdxcompiler.so" ] || { echo "no bin/dxc-linux (or bin/dxc) + lib/libdxcompiler.so in $dxc" >&2; exit 2; }
[ -f "$data/default.xex" ] || { echo "no default.xex in $data" >&2; exit 2; }

mkdir -p "$out/shader_tools/vulkan" "$out/shader_tools/dxc-linux/bin" "$out/shader_tools/dxc-linux/lib" \
  "$out/logs" "$out/userdata" "$out/shader_cache/vulkan"
install -m 755 "$build/superman_returns" "$out/superman_returns"
install -m 755 "$sdk/lib/librexruntime.so" "$out/librexruntime.so"
for s in runtime_vulkan_shader.py compile_vulkan.py spirv_metadata.py validate_vulkan_corpus.py vulkan_contract.py \
         vulkan_global_contract.py; do
  install -m 644 "$ROOT/tools/shaders/$s" "$out/shader_tools/vulkan/$s"
done
install -m 755 "$emitter" "$out/shader_tools/vulkan/sr_xenosrecomp"
install -m 644 "$common" "$out/shader_tools/vulkan/shader_common.h"
install -m 755 "$dxc_bin" "$out/shader_tools/dxc-linux/bin/$(basename "$dxc_bin")"
for l in libdxcompiler.so libdxil.so; do
  [ -f "$dxc/lib/$l" ] && install -m 755 "$dxc/lib/$l" "$out/shader_tools/dxc-linux/lib/$l"
done
ln -sfn "dxc-linux/bin/$(basename "$dxc_bin")" "$out/shader_tools/dxc"
install -m 755 "$ROOT/scripts/linux/play-superman.sh" "$out/play-superman.sh"
install -m 755 "$ROOT/scripts/linux/play-superman-16x9.sh" "$out/play-superman-16x9.sh"
# The game folder becomes the start script's default (SR_GAME_DATA still wins).
data_abs="$(cd "$data" && pwd)"
escaped="$(printf '%s' "$data_abs" | sed -e 's/[\\&|]/\\&/g')"
sed -i "s|^GAME_DATA=\"\${SR_GAME_DATA:-\$HERE/game}\"|GAME_DATA=\"\${SR_GAME_DATA:-$escaped}\"|" "$out/play-superman.sh"
grep -qF "$data_abs" "$out/play-superman.sh" || { echo "could not set the game folder in play-superman.sh" >&2; exit 1; }
"$out/shader_tools/dxc" --version >/dev/null || { echo "the copied DXC does not start" >&2; exit 1; }
echo "play folder: $out (next: scripts/linux/build_shader_library.sh $out $data_abs)"
