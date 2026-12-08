#!/bin/bash
# Package <rbf> + <overlay.dtbo> as an fpga-reconfig artifact and deploy it.
#   ./deploy.sh board.rbf ../04-board-services/overlay_ghrd.dtbo [name]
# The .dtbo is not in the repo; build it from its .dts:
#   dtc -@ -I dts -O dtb -o ../04-board-services/overlay_ghrd.dtbo ../04-board-services/overlay_ghrd.dts
# Packaging and deploy are the backend's own (2-remote-lab/06-backend/mender_client.py).
# Creds: see mender-env.sh.
set -eu
RBF=$(realpath "$1"); DTB=$(realpath "$2"); shift 2
cd "$(dirname "$0")/../.."
. ./lab.env
. 2-remote-lab/05-ota-artifacts/mender-env.sh
exec "$BACKEND_PY" 2-remote-lab/06-backend/mender_client.py deploy-rbf "$RBF" "$DTB" "$@"
