#!/usr/bin/env bash
set -euo pipefail
command -v xdotool >/dev/null || { printf "xdotool is required for the isolated gesture test\n" >&2; exit 1; }
bt=${1:?usage: bash tests/maker_pane_wx.sh BUILD_SOURCE_ROOT}
wx="$bt/deps/build/OrcaSlicer_dep/usr/local/bin/wx-config"
ui=src/slic3r/Cloud/Providers/Bambu/UI
out=$(mktemp -d "${TMPDIR:?}/maker-pane.XXXXXXXX")
c++ -std=c++17 -DwxDEBUG_LEVEL=0 -Wall -Wextra -I"$ui" -Isrc -isystem "$bt/deps_src/miniz" $($wx --cxxflags) \
    $(pkg-config --cflags webkit2gtk-4.1) tests/maker_pane_wx.cpp \
    "$bt/build/deps_src/miniz/Release/libminiz_static.a" $("$wx" --libs webview,core,base) \
    $(pkg-config --libs webkit2gtk-4.1) -Wl,--wrap=webkit_web_view_download_uri -o "$out/check"
run() {
    printf 'Case: %s\n' "$1"
    env -u WAYLAND_DISPLAY GDK_BACKEND=x11 GDK_SCALE=1 HOME="$out" MAKER_FIXTURE_HOME="$out" \
        LIBGL_ALWAYS_SOFTWARE=1 WEBKIT_DISABLE_DMABUF_RENDERER=1 XDG_CONFIG_HOME="$out/config" \
        XDG_CACHE_HOME="$out/cache" XDG_DATA_HOME="$out/share" timeout 30 xvfb-run -a "$out/check" "$1"
}
run route
run bridge
run frame
run webkit
run seed
run other
run region
run restore
run logout