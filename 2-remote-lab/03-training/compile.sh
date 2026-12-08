#!/bin/bash
# 2-remote-lab/02-models/<name>/model.xml -> 2-remote-lab/02-models/<name>/graph.bin with the FPGA AI Suite
# compiler for the board's arch, then sanity-check the placement report.
#   ./compile.sh fruit
set -eu
cd "$(dirname "$0")/../.."
. ./lab.env
cd "2-remote-lab/02-models/$1"
[ -f "$(basename "$DLA_ARCH")" ] || {   # exactly one .arch per model dir
    [ -f "$DLA_ARCH" ] || { echo "missing $DLA_ARCH (not in the repo, see docs/NOT_INCLUDED.md; set DLA_ARCH in lab.env)" >&2; exit 1; }
    rm -f ./*.arch; cp "$DLA_ARCH" .; }
set +u; source "$OPENVINO_ROOT/setupvars.sh" >/dev/null; source "$AI_SUITE_ROOT/dla/bin/init_env.sh" >/dev/null; set -u
rm -rf dlac-report && mkdir dlac-report && cd dlac-report
dla_compiler --march "../$(basename "$DLA_ARCH")" --network-file ../model.xml \
    --foutput-format dla_compiled_result --o ../graph.bin --fdisplay-device 2>&1 | tail -15
cd ..
echo "--- layers not on FPGA:"
awk -F, 'NR>1 && $2!="FPGA"' dlac-report/*_dla_layer_device.csv
N_CPU=$(awk -F, 'NR>1 && $2!="FPGA" && $3!="Result"' dlac-report/*_dla_layer_device.csv | wc -l)
[ "$N_CPU" -le 1 ] || { echo "more than the softmax landed on the CPU" >&2; exit 1; }
echo "--- ddr:"; cat dlac-report/ddr_buffer_info_*.txt
head -c 16 graph.bin | tr '\0' '\n' | head -1 | grep -qx "HETERO:FPGA,CPU" || { echo "graph.bin device header wrong" >&2; exit 1; }
N=$(wc -l < categories.txt)
grep -q "<dim>$N</dim>" model.xml || { echo "model.xml has no [1,$N] tensor" >&2; exit 1; }
ls -l graph.bin
