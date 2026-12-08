#!/bin/bash
# Build a coredla-model artifact from ../02-models/<dir>/: ../build/coredla-model-<name>-<ver>.mender,
# <name> read from <dir>/name.
# Model dir: graph.bin (dla_compiler output), categories.txt, one *.arch, name.
# The DLA bitstream + overlay are the same for every model (arch fixed).
#   ./build-model.sh imagenet
set -eu
cd "$(dirname "$0")/../.."
. ./lab.env
M=2-remote-lab/02-models/$1
RBF=${RBF:-$DLA_RBF}
DTB=${DTB:-2-remote-lab/04-board-services/overlay_dla.dtbo}
for f in graph.bin categories.txt name; do [ -f "$M/$f" ] || { echo "missing $M/$f" >&2; exit 1; }; done
[ -f "$RBF" ] || { echo "missing DLA bitstream $RBF (not in the repo, see docs/NOT_INCLUDED.md; set DLA_RBF in lab.env)" >&2; exit 1; }
[ -f "$DTB" ] || { echo "missing $DTB: dtc -@ -I dts -O dtb -o $DTB ${DTB%.dtbo}.dts" >&2; exit 1; }
mkdir -p build
ARCH=$(ls "$M"/*.arch)
VER=$(cat "$M/graph.bin" "$M/categories.txt" "$ARCH" "$RBF" "$DTB" | sha256sum | cut -c1-8)
NAME=coredla-model-$(cat "$M/name")-$VER   # catalog name: fruit-v1/name is "fruit"
STAGE=$(mktemp -d); trap 'rm -rf "$STAGE"' EXIT
cp "$RBF" "$STAGE/output_design.core.rbf"; cp "$DTB" "$STAGE/my_overlay.dtb"   # names fixed by the board module
mender-artifact write module-image -T coredla-model -t de25-nano -n "$NAME" -o build/$NAME.mender \
    -f "$STAGE/output_design.core.rbf" -f "$STAGE/my_overlay.dtb" \
    -f "$M/graph.bin" -f "$M/categories.txt" -f "$M/name" -f "$ARCH" >/dev/null
ls -l build/$NAME.mender
