#!/bin/sh
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
page="$root/docs/manual/manual.html"
trap 'rm -f "$page"' EXIT
version=$(sed -n 's/^project(Septima VERSION \([0-9.]*\).*/\1/p' "$root/CMakeLists.txt")
sed "s/@VERSION@/$version/g" "$root/docs/manual/manual.src.html" > "$page"
"${WEASYPRINT:-weasyprint}" "$page" "$root/docs/Septima-Manual.pdf"
