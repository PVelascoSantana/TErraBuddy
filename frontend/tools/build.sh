#!/usr/bin/env bash
# Build minified frontend assets for the device's web filesystem.

set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
FRONTEND="$ROOT/frontend"
SRC="$FRONTEND/src"
OUT="${TERRABUDDY_WEB_OUT:-$ROOT/TErraBuddy/data/www}"
BIN="$FRONTEND/node_modules/.bin"

mkdir -p "$OUT"/{js,css,assets}

echo "Building JavaScript..."
"$BIN/esbuild" "$SRC"/js/*.js \
    --minify \
    --format=esm \
    --outdir="$OUT/js"

echo "Building CSS..."
"$BIN/esbuild" "$SRC"/css/*.css \
    --minify \
    --outdir="$OUT/css"

echo "Copying SVG assets..."
for asset in "$SRC"/assets/*.svg; do
    python3 "$FRONTEND/tools/compact_svg.py" "$asset" "$OUT/assets/${asset##*/}"
done

echo "Building HTML..."
"$BIN/html-minifier-terser" \
    --collapse-whitespace \
    --remove-comments \
    -o "$OUT/index.html" \
    "$SRC/index.html"

echo "Build completed."
python "$FRONTEND/tools/measure_assets.py"
