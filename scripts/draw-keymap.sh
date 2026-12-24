#!/usr/bin/env bash
# config/cornix.keymap から印刷用の配列図（画面用の SVG・PNG と、A4 横 3 ページの PDF）を作る。
# 使い方: scripts/draw-keymap.sh <出力先ディレクトリ>
# 要るもの: keymap（keymap-drawer）、rsvg-convert（librsvg）
#   手元では: nix shell nixpkgs#keymap-drawer nixpkgs#librsvg -c scripts/draw-keymap.sh out
#   CI では .github/workflows/keymap-drawing.yml が同じスクリプトを回し、keymap-drawing ブランチに置く。
set -euo pipefail

out=${1:?出力先ディレクトリを指定する}
root=$(cd "$(dirname "$0")/.." && pwd)
cfg="$root/keymap-drawer/config.yaml"
mkdir -p "$out"

# 印刷するレイヤー。layer_8 はどのキーからも入れないので載せない。
# 入れる経路ができたらここに足す（--select-layers は display-name、無ければノード名で指定する）。
layers=(Base num Symbols Navi Onishi Mouse Adjust appswin)

keymap -c "$cfg" parse -z "$root/config/cornix.keymap" >"$out/cornix.yaml"

# raw_binding_map に無い behavior は、図に &名前 のまま出る（include が解決できなくても parse は成功する）。
if grep -nE "&[A-Za-z_]" "$out/cornix.yaml" >&2; then
  echo "凡例の無い behavior が図に残っている。keymap-drawer/config.yaml の raw_binding_map に足す" >&2
  exit 1
fi

# 名前の食い違い（display-name の重複・改名）で載せるはずのレイヤーが消えたら止める。
for l in "${layers[@]}"; do
  grep -q "^  $l:\$" "$out/cornix.yaml" || { echo "レイヤー $l が見つからない" >&2; exit 1; }
done

keymap -c "$cfg" draw "$out/cornix.yaml" -j "$root/config/cornix.json" \
  --select-layers "${layers[@]}" >"$out/cornix.svg"

# 印刷用は A4 横 3 ページに分け、キーを大きく刷る（1 枚に全部だとキーが 7mm 角ほどになる）。
# 大西は別の紙に刷る。コンボは、その紙に載るレイヤーで効くものだけが載る。
pages=("Base num Symbols Navi" "Mouse Adjust appswin" "Onishi")
svgs=()
for i in "${!pages[@]}"; do
  read -ra sel <<<"${pages[$i]}"
  keymap -c "$cfg" draw "$out/cornix.yaml" -j "$root/config/cornix.json" \
    --select-layers "${sel[@]}" >"$out/page$((i + 1)).svg"
  svgs+=("$out/page$((i + 1)).svg")
done
rsvg-convert -f pdf --background-color=white --page-width=297mm --page-height=210mm --keep-aspect-ratio \
  --width=287mm --height=200mm --left=5mm --top=5mm \
  -o "$out/cornix.pdf" "${svgs[@]}"
rm -- "${svgs[@]}"
rsvg-convert -f png --background-color=white -w 2400 -o "$out/cornix.png" "$out/cornix.svg"
