#!/bin/bash
# Superman Returns on Linux, always in 16:9 (the game's own shape, black bars on the 16:10 Deck screen), whatever
# the in-game settings say about the screen shape; everything else as play-superman.sh. A fallback: to switch
# for good, use play-superman.sh and pause menu -> GRAPHICS OPTIONS -> ASPECT RATIO.
HERE="$(cd "$(dirname "$(readlink -f "$0")")" && pwd)"
SR_ASPECT=16:9 exec "$HERE/play-superman.sh" "$@"
