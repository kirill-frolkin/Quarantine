#!/bin/sh
set -eu
: "${DEMO_TOKEN:?Set DEMO_TOKEN (at least 24 characters)}"
[ "${#DEMO_TOKEN}" -ge 24 ] || exit 1
export DISPLAY=:77 HOME=/tmp XDG_RUNTIME_DIR=/tmp/runtime LIBGL_ALWAYS_SOFTWARE=1
mkdir -m 700 "$XDG_RUNTIME_DIR"
Xvfb :77 -screen 0 1100x720x24 -nolisten tcp -ac &
sleep 1
openbox --config-file /viewer/window.xml &
x11vnc -display :77 -localhost -forever -shared -nopw -rfbport 5900 -noxdamage -quiet -nosel -noclipboard &
sleep 1
bridge &
server=$!
unset DEMO_TOKEN
export REMOTE_DEMO=1
while kill -0 "$server" 2>/dev/null; do
    QuarantineDB --demo
done
exit 1
