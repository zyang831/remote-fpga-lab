# Sourced from the repo root by the OTA scripts before they run mender_client.py:
# Mender server, login and board id from the environment, else from the
# backend's lab-backend.env (the systemd unit reads the same file).
if [ -z "${MENDER_URL:-}" ] || [ -z "${MENDER_USER:-}" ] || [ -z "${MENDER_PASS:-}" ] || [ -z "${DEVICE_ID:-}" ]; then
    MENDER_ENV=2-remote-lab/06-backend/lab-backend.env
    [ -f "$MENDER_ENV" ] || { echo "MENDER_URL, MENDER_USER, MENDER_PASS, DEVICE_ID not all set and no $MENDER_ENV" >&2; exit 1; }
    set -a; . "$MENDER_ENV"; set +a
fi
