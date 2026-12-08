# 05-ota-artifacts: build and deploy Mender artifacts

Scripts that run on the lab PC. They package files as Mender artifacts in `build/` at the repository root, and deploy them to the board.

Run them from any folder. They read paths from [`lab.env`](../../lab.env). The deploy scripts call the backend's own Mender client (`2-remote-lab/06-backend/mender_client.py`) through `$BACKEND_PY`, so set up the backend virtualenv first.

## Mender credentials

The deploy scripts need `MENDER_URL`, `MENDER_USER`, `MENDER_PASS` and `DEVICE_ID`. `mender-env.sh` takes them from your shell. If any is missing, it reads them from `2-remote-lab/06-backend/lab-backend.env`.

## Scripts

| script | what it does | example |
|---|---|---|
| `build-model.sh` | packages a model folder as a `coredla-model` artifact | `./build-model.sh flag` |
| `build-user-model.sh` | compiles an uploaded IR and packages it. The backend calls it. | `./build-user-model.sh <name>` |
| `build-runtime.sh` | builds `dla-server` and packages the runtime as a `coredla-runtime` artifact | `./build-runtime.sh` |
| `deploy.sh` | packages a bitstream and overlay as an `fpga-reconfig` artifact, then deploys it | `./deploy.sh board.rbf ../04-board-services/overlay_ghrd.dtbo` |
| `mender-deploy.sh` | deploys an artifact by name, or a `.mender` file, and waits for the result | `./mender-deploy.sh coredla-model-flag-73107bc0` |
| `reset.sh` | puts the lab back in a known good state: board on the default fruit model, backend restarted | `./reset.sh` |
| `mender-env.sh` | loads the Mender credentials. The other scripts source it. | |

`deploy.sh` needs a compiled overlay. Build it from its source:

```bash
dtc -@ -I dts -O dtb -o ../04-board-services/overlay_ghrd.dtbo ../04-board-services/overlay_ghrd.dts
```
