#!/bin/sh
set -eu
if [ "$#" -eq 0 ]; then
    : "${DEMO_TOKEN:?Set DEMO_TOKEN (at least 24 characters)}"
    exec bridge
fi

# Отдельные экран и каталог для одного подключения с телефона.
unset DEMO_TOKEN
umask 077
work=$(mktemp -d)
export DISPLAY=":$1" HOME="$work" XDG_RUNTIME_DIR="$work" LIBGL_ALWAYS_SOFTWARE=1
export QUARANTINE_DATA="$work/data"
cleanup() {
    trap - EXIT INT TERM
    # После разрыва связи x11vnc иногда зависает при закрытии экрана.
    if [ -n "${vnc:-}" ]; then kill -KILL "$vnc" 2>/dev/null || true; fi
    for pid in ${app:-} ${wm:-} ${display:-}; do
        kill "$pid" 2>/dev/null || true
    done
    wait || true
    rm -rf "$work"
}
trap cleanup EXIT
trap 'exit 0' INT TERM
Xvfb "$DISPLAY" -screen 0 1100x720x24 -nolisten tcp -ac &
display=$!
sleep 1
openbox --config-file /viewer/window.xml >&2 &
wm=$!
x11vnc -display "$DISPLAY" -localhost -once -nopw -rfbport "$2" -noxdamage -quiet -nosel -noclipboard &
vnc=$!
QuarantineDB >&2 &
app=$!
wait "$app"
