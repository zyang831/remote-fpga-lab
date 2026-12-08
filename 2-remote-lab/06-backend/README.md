# 06-backend: lab backend and web UI

A FastAPI service on the lab PC. It runs the student queue, takes uploaded bitstreams and models, deploys them through Mender, and serves the web UI on port 8000.

## Set up

Run these from this folder:

```bash
python3.12 -m venv .venv
.venv/bin/pip install -r requirements.txt
cp lab-backend.env.example lab-backend.env
chmod 600 lab-backend.env
```

Fill in `lab-backend.env`: the Mender URL, account, password and the board's device ID. The backend reads the board address and stream URL from [`lab.env`](../../lab.env) at the repository root.

## Run

For a quick test:

```bash
set -a; . ./lab-backend.env; set +a
.venv/bin/uvicorn main:app --host 0.0.0.0 --port 8000
```

To run it as a service, replace `<repo>` and `<user>` in `lab-backend.service`. Then install it as a systemd unit.

## Test

Each test file is a plain script. It prints `ok:` per passing test.

```bash
.venv/bin/python test_main.py
.venv/bin/python test_catalog.py
.venv/bin/python test_mender_preflight.py
.venv/bin/python test_queue_manager.py
```

`test_queue_manager.py` runs a shell script, so run it on Linux or WSL.

## Files

| file | what it does |
|---|---|
| `main.py` | HTTP routes |
| `queue_manager.py` | the session queue and the background loop that programs, switches and builds |
| `catalog.py` | the model list, read from `build/coredla-model-*.mender` |
| `mender_client.py` | the Mender client. The scripts in `05-ota-artifacts/` also use it from the command line. |
| `model_upload.py` | checks an uploaded model against the reference IR |
| `board_infer.py` | reads the live camera stream and the staged model from the board's `dla-server`, over SSH |
| `config.py`, `labenv.py` | settings. `labenv.py` loads `lab.env`. |
| `static/` | the web UI and the training notebook |
