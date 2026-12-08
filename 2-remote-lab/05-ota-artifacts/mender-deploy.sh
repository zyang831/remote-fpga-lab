#!/bin/bash
# Deploy to the coredla board and wait: an artifact already on the Mender server,
# or a .mender file (uploaded first unless the server has one of that name).
#   ./mender-deploy.sh <artifact-name | file.mender>
# The Mender calls, success rule and timeout abort are the backend's own
# (2-remote-lab/06-backend/mender_client.py). Creds: see mender-env.sh.
set -eu
T=$1; [ -f "$T" ] && T=$(realpath "$T")
cd "$(dirname "$0")/../.."
. ./lab.env
. 2-remote-lab/05-ota-artifacts/mender-env.sh
exec "$BACKEND_PY" 2-remote-lab/06-backend/mender_client.py deploy "$T"
