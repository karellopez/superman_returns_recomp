#!/bin/bash
# Superman Returns - start script for the native Linux build (Steam Deck / SteamOS).
#
# Put this file in the play folder made by scripts/linux/make_play_folder.sh (next to the program
# superman_returns, librexruntime.so, superman_returns_vulkan.srvk and shader_tools/) and add it to Steam as a
# non-Steam game. Do not give it a compatibility tool (no Proton): it starts the Linux program directly.
#
# The graphics settings (resolution, display mode, 16:10 or 16:9, HUD placement, FPS limit, VSync, FXAA, texture
# filtering, shadow quality, FPS counter, render scale and its upscaler) are chosen in the game: pause menu ->
# GRAPHICS OPTIONS. They are saved in userdata/settings.ini and read at the next start; without that file the game
# starts with the Steam Deck settings (1280x800 fullscreen, 16:10, 30 FPS, VSync on, FXAA on, 16x anisotropic
# filtering, medium shadows, render scale 100 %).
#
# Environment variables (all optional):
#   SR_GAME_DATA   the game folder that holds default.xex and DATA/ (read only), default game/ next to this script
#   SR_USER_DATA   saves, achievements and settings.ini, default userdata/ next to this script
#   Overrides for one start (they win over the in-game settings; leave them unset to use the menu):
#   SR_ASPECT      16:10 or 16:9
#   SR_FPS_LIMIT   FPS limit (0 = unlimited)
#   SR_WIDTH / SR_HEIGHT  window size (both together)
#   SR_PLAY_TEST=1 test mode for automated checks: NO SOUND (silent audio output and no sound server reachable),
#                  the game inside a headless gamescope (nothing on the screen), logs and a copy of userdata/ in
#                  SR_PLAY_TEST_DIR. Saves in userdata/ are never written in test mode. SR_PLAY_TEST_ENV may add
#                  VAR=value pairs for the game.
# Extra arguments are passed to the game; one that names an option of the script replaces the script's own.
set -u

HERE="$(cd "$(dirname "$(readlink -f "$0")")" && pwd)"
GAME_DATA="${SR_GAME_DATA:-$HERE/game}"
ASPECT="${SR_ASPECT:-}"
FPS_LIMIT="${SR_FPS_LIMIT:-}"
WIDTH="${SR_WIDTH:-}"
HEIGHT="${SR_HEIGHT:-}"
USER_DATA="${SR_USER_DATA:-$HERE/userdata}"
LOG_DIR="$HERE/logs"
TEST="${SR_PLAY_TEST:-0}"

case "$ASPECT" in ""|16:10|16:9) ;; *) echo "SR_ASPECT must be 16:10 or 16:9" >&2; exit 2 ;; esac
case "$FPS_LIMIT" in ""|[0-9]|[0-9][0-9]|[0-9][0-9][0-9]) ;; *) echo "SR_FPS_LIMIT must be a number" >&2; exit 2 ;; esac
if [ -n "$WIDTH$HEIGHT" ] && { [ -z "$WIDTH" ] || [ -z "$HEIGHT" ]; }; then
  echo "SR_WIDTH and SR_HEIGHT go together" >&2; exit 2
fi
if [ ! -f "$GAME_DATA/default.xex" ] || [ ! -d "$GAME_DATA/DATA" ]; then
  echo "Game data not found: $GAME_DATA (needs default.xex and DATA/; set SR_GAME_DATA)" >&2; exit 2
fi
cd "$HERE" || exit 2

if [ "$TEST" = 1 ]; then
  T="${SR_PLAY_TEST_DIR:?SR_PLAY_TEST=1 needs SR_PLAY_TEST_DIR (a folder for the test logs)}"
  mkdir -p "$T/home"
  LOG_DIR="$T"
  # The test works on a copy of the saves, never on userdata/ itself.
  if [ ! -d "$T/userdata" ]; then
    if [ -d "$USER_DATA" ]; then cp -a "$USER_DATA" "$T/userdata"; else mkdir -p "$T/userdata"; fi
  fi
  USER_DATA="$T/userdata"
  : > "$T/empty-alsa.conf"
fi
mkdir -p "$USER_DATA" "$LOG_DIR"

# The runtime keeps the guest memory in /dev/shm/xenia_memory_<n> and removes it on a clean exit. A killed run
# leaves it behind (several GB of RAM): remove such files when no running process uses them.
clean_shm() {
  local f
  for f in /dev/shm/xenia_memory_*; do
    [ -e "$f" ] || continue
    [ -O "$f" ] || continue
    grep -qsF "$f" /proc/[0-9]*/maps || rm -f "$f"
  done
}
clean_shm

stamp="$(date +%Y%m%d-%H%M%S)"
LOG="$LOG_DIR/game-$stamp.log"
OUT="$LOG_DIR/stdout-$stamp.txt"
if [ "$TEST" != 1 ]; then
  # Keep the newest 10 logs.
  ls -1t "$LOG_DIR"/game-*.log 2>/dev/null | tail -n +11 | xargs -r -d '\n' rm -f
  ls -1t "$LOG_DIR"/stdout-*.txt 2>/dev/null | tail -n +11 | xargs -r -d '\n' rm -f
fi

# The options the in-game settings own (window size, fullscreen, aspect, FPS limit, VSync, FXAA, texture
# filtering, shadow quality, render scale, upscaler, FSR 1 sharpness) are not given here: a command-line option
# would win over the menu. Only the overrides above add them.
args=(
  --sr_renderer=native --sr_preset=custom --sr_native_api=vulkan
  --sr_skip_intro=true --sr_render_scale=100
  --sr_native_msaa_samples=1
  --sr_rt_shadows=false --sr_character_shadows=false --sr_rt_reflections=false --sr_dlss=off --sr_lsfg=false
  --mnk_mode=false --mnk_mouse=false
  "--game_data_root=$GAME_DATA" "--user_data_root=$USER_DATA" "--log_file=$LOG"
)
[ -n "$ASPECT" ] && args+=("--sr_aspect=$ASPECT")
[ -n "$FPS_LIMIT" ] && args+=("--sr_native_fps_limit=$FPS_LIMIT")
[ -n "$WIDTH" ] && args+=("--window_width=$WIDTH" "--window_height=$HEIGHT")
# The runtime refuses a command line that names an option twice: an extra argument replaces the script's own.
declare -A given=()
for a in "$@"; do case "$a" in --*) given["${a%%=*}"]=1 ;; esac; done
own=()
for a in "${args[@]}"; do [ -n "${given["${a%%=*}"]:-}" ] || own+=("$a"); done
args=("${own[@]}")

# The Vulkan window surface is XCB: SDL must use X11 (XWayland in a Wayland session).
export SDL_VIDEO_DRIVER=x11 SDL_VIDEODRIVER=x11
# Libraries: the system's, plus librexruntime.so next to the program (RUNPATH $ORIGIN). Steam may hand its own
# runtime library paths to non-Steam games; they are not needed here.
unset LD_LIBRARY_PATH

echo "[$(date +%T)] start: settings $USER_DATA/settings.ini, overrides: aspect ${ASPECT:-no}, fps limit ${FPS_LIMIT:-no}, size ${WIDTH:-no}${HEIGHT:+x$HEIGHT}, data $GAME_DATA" > "$OUT"
if [ "$TEST" = 1 ]; then
  # Silent by construction: the null audio output, and no sound server the process could reach. Its runtime
  # folder is a private one that holds only gamescope's own socket (for gamescope's Vulkan WSI layer, as in Game
  # Mode), not the PipeWire or PulseAudio sockets.
  rt="$T/runtime"; rm -rf "$rt"; mkdir -p "$rt"; chmod 700 "$rt"
  gw="${WIDTH:-1280}"; gh="${HEIGHT:-800}"
  gamescope --backend headless -W "$gw" -H "$gh" -w "$gw" -h "$gh" -r 90 -- \
    env -u XDG_RUNTIME_DIR SR_REAL_RUNTIME_DIR="${XDG_RUNTIME_DIR:-}" SR_TEST_RUNTIME_DIR="$rt" \
    SR_AUDIO_NULL=1 SDL_AUDIO_DRIVER=pipewire PIPEWIRE_REMOTE=nonexistent-remote \
    PULSE_SERVER=unix:/nonexistent ALSA_CONFIG_PATH="$T/empty-alsa.conf" \
    HOME="$T/home" XDG_DATA_HOME="$T/home/.local/share" XDG_CONFIG_HOME="$T/home/.config" \
    XDG_CACHE_HOME="$T/home/.cache" ${SR_PLAY_TEST_ENV:-} \
    bash -c 'w="${GAMESCOPE_WAYLAND_DISPLAY:-}"
             if [ -n "$w" ] && [ -n "$SR_REAL_RUNTIME_DIR" ] && [ -S "$SR_REAL_RUNTIME_DIR/$w" ]; then
               ln -s "$SR_REAL_RUNTIME_DIR/$w" "$SR_TEST_RUNTIME_DIR/$w"; fi
             export XDG_RUNTIME_DIR="$SR_TEST_RUNTIME_DIR"; unset SR_REAL_RUNTIME_DIR
             exec "$@"' sr-test "$HERE/superman_returns" "${args[@]}" "$@" >> "$OUT" 2>&1
else
  "$HERE/superman_returns" "${args[@]}" "$@" >> "$OUT" 2>&1
fi
rc=$?
echo "[$(date +%T)] exit code $rc" >> "$OUT"
clean_shm
exit $rc
