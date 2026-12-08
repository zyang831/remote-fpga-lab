#!/bin/bash
# Phase 3: turn an uploaded IR in ../02-models/<name>/ (model.xml, model.bin,
# categories.txt, name) into a coredla-model artifact. Called by lab-backend
# after its xml/categories validation; the backend's catalog finds the result,
# ../../build/coredla-model-<name>-<ver>.mender, so stdout is only progress.
#   ./build-user-model.sh <name>
# 1. CPU-plugin smoke: the .bin loads against the .xml and answers [1,N] on
#    one image (there is no x86 emulator build, see docs/archive/MODEL_TRAINING_PLAN.md).
# 2. 2-remote-lab/03-training/compile.sh: dla_compiler + placement/DDR checks.
# 3. build-model.sh: bundle with the DLA bitstream + overlay.
set -euo pipefail   # pipefail: a failed build-model.sh must not exit 0 through `| tail`
cd "$(dirname "$0")/../.."
. ./lab.env
NAME=$1
M=2-remote-lab/02-models/$NAME
for f in model.xml model.bin categories.txt name; do [ -f "$M/$f" ] || { echo "missing $M/$f" >&2; exit 1; }; done
N=$(wc -l < "$M/categories.txt")
SMOKE_IMG=demo-images/fruit/apple_00.jpg
[ -f "$SMOKE_IMG" ] || { echo "missing $SMOKE_IMG: run 2-remote-lab/03-training/get_fruit.py once" >&2; exit 1; }

echo "=== checking the model loads and answers ($N classes)"
"$OPENVINO_PY" - "$M" "$N" "$SMOKE_IMG" <<'EOF'
import sys, numpy as np, openvino as ov
from PIL import Image
m, n = sys.argv[1], int(sys.argv[2])
cm = ov.Core().compile_model(f"{m}/model.xml", "CPU")
img = Image.open(sys.argv[3]).convert("RGB").resize((224, 224))
p = cm(np.asarray(img, dtype=np.float32).transpose(2, 0, 1)[None])[0]
assert p.shape == (1, n), f"output shape {p.shape}, expected (1, {n})"
assert abs(p.sum() - 1) < 1e-3 and np.isfinite(p).all(), "output is not a probability vector"
print("ok: [1,%d], argmax %d" % (n, p.argmax()))
EOF

echo "=== compiling for the FPGA (dla_compiler, about a minute)"
2-remote-lab/03-training/compile.sh "$NAME"

echo "=== bundling with the FPGA design"
2-remote-lab/05-ota-artifacts/build-model.sh "$NAME"
