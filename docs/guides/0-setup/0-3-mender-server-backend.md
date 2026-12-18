# Set up the Mender server, the backend and the OTA scripts

This is step 3 of the [setup path](0-1-prerequisites.md). It starts the Mender server, Tailscale, the lab backend and the OTA artifact scripts on the lab PC. Most checks run without the board.

**Time (our estimate):** about two hours, mostly Docker image downloads.

**Where it fits:** do it while the long builds of [REPLICATION.md](../../REPLICATION.md) run. It is the server side of steps 6 and 7. [2-05-mender-ota-tailscale](../2-remote-lab/2-05-mender-ota-tailscale.md) holds the Mender and Tailscale commands. This guide gives the order and the checks.

## What you need

- The tools from [0-2](0-2-lab-pc-tools.md): Docker and the Compose plugin, Tailscale, Python 3.12, `mender-artifact`, and the repository with `lab.env` set.
- A Tailscale account (the free plan is enough).

None of the steps needs the board or the build outputs.

## Step 1. Tailscale and the Mender server

Follow [2-05](../2-remote-lab/2-05-mender-ota-tailscale.md) Part 1, sections 1.1 to 1.6. Do these in order:

1. 1.1 and 1.2: check Docker and Tailscale (installed in 0-2), enable MagicDNS and get the certificate for the lab PC's MagicDNS name.
2. 1.3 and 1.4: clone `mender-server` and set the hostname and certificate.
3. 1.5: start the stack and create the admin user.

Write down the server URL (`https://<host>.tailXXXX.ts.net`), the admin email and the admin password. You need them in step 3.

**Checks:**

```bash
cd ~/mender-server && docker compose ps       # every service is Up or healthy (project name: mender; see 2-05 1.5)
curl -sfL -o /dev/null -w '%{http_code}\n' https://<host>.tailXXXX.ts.net/    # 200 (after the redirect to /ui/)
```

Log in once in a browser to confirm the certificate has no warning.

## Step 2. The backend environment

```bash
cd 2-remote-lab/06-backend
python3.12 -m venv .venv                      # or: uv venv --python 3.12 .venv
.venv/bin/pip install -r requirements.txt     # or: uv pip install --python .venv/bin/python -r requirements.txt
```

**Check:** run the four test files. Each prints one `ok:` line per passing test and needs no board or server.

```bash
for t in test_main test_catalog test_mender_preflight test_queue_manager; do .venv/bin/python $t.py | tail -1; done
```

## Step 3. Credentials

```bash
cp lab-backend.env.example lab-backend.env
chmod 600 lab-backend.env
```

Fill in `MENDER_URL`, `MENDER_USER` and `MENDER_PASS` from step 1. Leave `DEVICE_ID` empty. REPLICATION step 6 fills it in, when the board exists in Mender. The file is in `.gitignore`. Never commit it.

**Check:** log in to the Mender API with these values. The command prints a token length, not the token:

```bash
set -a; . ./lab-backend.env; set +a
curl -sf -u "$MENDER_USER:$MENDER_PASS" -X POST "$MENDER_URL/api/management/v1/useradm/auth/login" | wc -c
```

A number above 100 means the login works. No output means the URL or the credentials are wrong.

## Step 4. Start the backend

```bash
set -a; . ./lab-backend.env; set +a
.venv/bin/uvicorn main:app --host 0.0.0.0 --port 8000
```

**Check** (second terminal): `curl -sf -o /dev/null -w '%{http_code}\n' localhost:8000/` prints `200` and the web UI loads in a browser. `/session/model` reads the live model from the board over SSH, so it returns an error until the board exists. That is expected. To run it as a service, follow [REPLICATION.md](../../REPLICATION.md) step 7.4.

## What comes next

The server and the backend now wait for the board. REPLICATION does the rest in build order:

- step 4.2 builds the first OTA artifact (`build-model.sh`) and checks it,
- step 5 runs `board_setup.sh` on the board, with `MENDER_URL` set to this server,
- step 6 accepts the device, sets `DEVICE_ID` and runs the first deployments.

## Common problems

| symptom | cause | fix |
|---|---|---|
| `docker compose ps` shows containers restarting | not enough RAM | free memory or use a PC with 16 GiB or more |
| the login `curl` prints nothing | wrong URL, or the certificate is not trusted on this PC | check `MENDER_URL` has no trailing slash. Test it in a browser. |
| `deploy.sh` says "not all set" | `lab-backend.env` is missing or empty | step 3 |
