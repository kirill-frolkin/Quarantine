#!/bin/sh
set -eu
: "${DISPLAY:?Для запуска нужен сеанс X11 или XWayland}"
data_dir=${1:-"$PWD/container-data"}
mkdir -p "$data_dir/inbox"
data_dir=$(cd "$data_dir" && pwd)
cookie=$(mktemp)
trap 'rm -f "$cookie"' EXIT
xauth nlist "$DISPLAY" | sed 's/^..../ffff/' | xauth -f "$cookie" nmerge -
[ -s "$cookie" ] || { echo 'Не найден ключ доступа X11 для текущего дисплея.' >&2; exit 1; }
docker run --rm --user "$(id -u):$(id -g)" --network none --cap-drop ALL \
  --security-opt no-new-privileges --read-only --tmpfs /tmp:mode=1777 \
  -e HOME=/tmp -e LIBGL_ALWAYS_SOFTWARE=1 -e DISPLAY -e XAUTHORITY=/run/xauthority -e QT_X11_NO_MITSHM=1 \
  -v "$cookie:/run/xauthority:ro" -v /tmp/.X11-unix:/tmp/.X11-unix:ro \
  -v "$data_dir:/data" quarantinedb:final
