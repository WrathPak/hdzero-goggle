#!/bin/sh
# Lumen phone download: a small web server for the DVR clips.
# usage: web_dvr.sh start|stop
#
# civetweb (in the goggles' system image) is preferred: it answers seek
# requests properly, which iPhones need to play video. The busybox httpd that
# ships with the app is the fallback; downloads work there, in-browser playback
# may not.
APP=${LUMEN_APP:-/mnt/app}
CLIPS=${LUMEN_CLIPS:-/mnt/extsd/DCIM/100HDZRO}
ROOT=${LUMEN_WEB_ROOT:-/tmp/www}
PORT=${LUMEN_WEB_PORT:-80}
CIVETWEB=${LUMEN_CIVETWEB:-/usr/bin/civetweb}
BB=$APP/services/busybox/busybox
WWW=$APP/www
PID=$ROOT.pid

stop() {
    if [ -f "$PID" ]; then
        kill "$(cat "$PID")" 2>/dev/null
        rm -f "$PID"
    fi
}

case "$1" in
start)
    stop
    rm -rf "$ROOT"
    mkdir -p "$ROOT/cgi-bin"
    cp "$WWW/index.html" "$WWW/favicon.svg" "$WWW/apple-touch-icon.png" "$WWW/manifest.json" "$ROOT/"
    cp "$WWW/cgi-bin/clips" "$WWW/cgi-bin/goggle" "$WWW/cgi-bin/flights" "$ROOT/cgi-bin/"
    chmod 755 "$ROOT/cgi-bin/clips" "$ROOT/cgi-bin/goggle" "$ROOT/cgi-bin/flights"
    ln -s "$CLIPS" "$ROOT/movies"
    if [ -x "$CIVETWEB" ]; then
        "$CIVETWEB" -document_root "$ROOT" -listening_ports "$PORT" \
            -cgi_pattern '**/cgi-bin/**' -cgi_interpreter /bin/sh \
            -enable_directory_listing no \
            -enable_keep_alive yes -keep_alive_timeout_ms 5000 -tcp_nodelay 1 \
            </dev/null >/dev/null 2>&1 &
    else
        "$BB" httpd -f -p "$PORT" -h "$ROOT" -c "$WWW/httpd.conf" </dev/null >/dev/null 2>&1 &
    fi
    echo $! > "$PID"
    ;;
stop)
    stop
    ;;
*)
    echo "usage: $0 start|stop" >&2
    exit 1
    ;;
esac
