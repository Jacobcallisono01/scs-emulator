#!/data/data/com.termux/files/usr/bin/sh
# Run under native Termux + Termux:X11, not PRoot. Start the Android X11 app separately.
set -eu
cd "$(dirname "$0")"
export DISPLAY="${DISPLAY:-:1}"
export SCS_AUDIO_BACKEND="${SCS_AUDIO_BACKEND:-sdl}"
make
exec ./scs "$@"
