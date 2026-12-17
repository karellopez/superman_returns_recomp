#!/bin/bash
# Superman Returns on Linux in 16:9 (the game's own shape, black bars on the 16:10 Deck screen). Same settings as
# play-superman.sh otherwise; use it as a fallback if something looks wrong in 16:10.
HERE="$(cd "$(dirname "$(readlink -f "$0")")" && pwd)"
SR_ASPECT=16:9 exec "$HERE/play-superman.sh" "$@"
