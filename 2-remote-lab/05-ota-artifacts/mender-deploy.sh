#!/bin/bash
# Deploy to the coredla board and wait: an artifact already on the Mender server,
# or a .mender file (uploaded first unless the server has one of that name).
#   ./mender-deploy.sh <artifact-name | file.mender>
# The Mender calls, success rule and timeout abort are the backend's own
# (2-remote-lab/06-backend/mender_client.py). Creds: MENDER_USER/MENDER_PASS from
# the environment, else 2-remote-lab/06-backend/lab-backend.env.
set -eu
T=$1; [ -f "$T" ] && T=$(realpath "$T")
cd "$(dirname "$0")/../.."
. ./lab.env
ENV=2-remote-lab/06-backend/lab-backend.env
if [ -z "${MENDER_USER:-}" ] || [ -z "${MENDER_PASS:-}" ]; then
    [ -f "$ENV" ] || { echo "MENDER_USER / MENDER_PASS not set and no $ENV" >&2; exit 1; }
    set -a; . "$ENV"; set +a
fi
exec "$BACKEND_PY" 2-remote-lab/06-backend/mender_client.py deploy "$T"
