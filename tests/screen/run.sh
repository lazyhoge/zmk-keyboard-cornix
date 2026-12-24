#!/usr/bin/env bash
# 状態画面の見た目の試験（ホストで動く。実機も ZMK も要らない）。
# boards/shields/cornix_screen/src の見た目の C を LVGL と一緒に gcc で直接ビルドし、メモリの画面に、5 つの解像度 ×
# いくつかの状態で描く。字が枠からはみ出ていないこと、部品どうしが重ならないことを調べ、PNG も書く。
#
# 使い方: tests/screen/run.sh [出力先]          既定は tests/screen/out（.gitignore 済み。一覧は出力先/sheet-240x320.png）
# 環境変数: LVGL_DIR  LVGL の場所（既定は tests/modules/lib/gui/lvgl、無ければ ~/.cache/zmk-cornix-ws/modules/lib/gui/lvgl）
#           CC        C コンパイラ（既定は gcc。無ければ nix-shell で借りる）
set -euo pipefail

here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
out=${1:-$here/out}

if [ -z "${CC:-}" ] && ! command -v gcc >/dev/null; then
    exec nix-shell -p gcc --run "'$0' $*"
fi
cc=${CC:-gcc}

lvgl=${LVGL_DIR:-}
if [ -z "$lvgl" ]; then
    for d in "$root/tests/modules/lib/gui/lvgl" "$HOME/.cache/zmk-cornix-ws/modules/lib/gui/lvgl"; do
        [ -f "$d/lvgl.h" ] && lvgl=$d && break
    done
fi
[ -f "$lvgl/lvgl.h" ] || { echo "LVGL not found (set LVGL_DIR)" >&2; exit 1; }

shield=$root/boards/shields/cornix_screen/src
build=$here/build
mkdir -p "$build/lvgl" "$out"

cflags=(-std=gnu11 -O1 -g -Wall -Wextra -Wno-unused-parameter -DLV_CONF_INCLUDE_SIMPLE -I"$here" -I"$lvgl" -I"$lvgl/src")

# LVGL itself, once (a different LVGL directory builds again)
stamp=$build/lvgl.stamp
if [ "$(cat "$stamp" 2>/dev/null || true)" != "$lvgl $(cat "$here/lv_conf.h" | cksum)" ]; then
    rm -f "$build"/lvgl/*.o
    # Everything LVGL has; what lv_conf.h does not switch on compiles to nothing.
    find "$lvgl/src" -name '*.c' -not -path '*/drivers/*' \
        -not -path '*/stdlib/micropython/*' -not -path '*/stdlib/rtthread/*' -not -path '*/stdlib/uefi/*' \
        > "$build/lvgl.list"
    xargs -a "$build/lvgl.list" -P "$(nproc)" -I{} sh -c '
        f={}; o="'"$build"'/lvgl/$(echo "${f#'"$lvgl"'/src/}" | tr / _).o"
        '"$cc"' '"${cflags[*]}"' -w -c "$f" -o "$o"' 
    echo "$lvgl $(cat "$here/lv_conf.h" | cksum)" > "$stamp"
fi

# the view, the fonts, the test
srcs=("$shield/screen_view.c" "$shield/screen_fonts.c" "$shield/screen_adv.c" "$shield"/fonts/cornix_font_*.c "$here/main.c")
"$cc" "${cflags[@]}" -I"$shield" -I"$root/include" "${srcs[@]}" "$build"/lvgl/*.o -lm -o "$build/screen-test"

"$build/screen-test" "$out"
echo "pictures: $out (sheet: $out/sheet-240x320.png)"
