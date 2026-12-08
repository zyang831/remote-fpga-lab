# Part 2: OTA and the remote lab

Everything after Part 1 check 2: the inference server, the models, the board services, Mender OTA, the lab backend and the paper's measurements. The folder numbers follow the build order in [docs/REPLICATION.md](../docs/REPLICATION.md).

| folder | contents | guide |
|---|---|---|
| [`01-dla-server/`](01-dla-server/README.md) | inference server that runs on the board | [1-03a-runtime-build](../docs/guides/1-03a-runtime-build.md) |
| [`02-models/`](02-models/README.md) | the fruit and flag models as OpenVINO IR | REPLICATION step 4 |
| [`03-training/`](03-training/README.md) | train, export and compile your own classifier | its README |
| [`04-board-services/`](04-board-services/README.md) | systemd units, Mender update modules and overlays for the board | [2-04-board-inference-services](../docs/guides/2-04-board-inference-services.md) |
| [`05-ota-artifacts/`](05-ota-artifacts/README.md) | scripts that build and deploy Mender artifacts | [2-05-mender-ota-tailscale](../docs/guides/2-05-mender-ota-tailscale.md) |
| [`06-backend/`](06-backend/README.md) | lab backend and web UI | REPLICATION step 7 |
| [`07-evidence/`](07-evidence/README.md) | measurement scripts and data behind the paper | [2-07-paper-results-reference](../docs/guides/2-07-paper-results-reference.md) |

The host scripts read their paths and addresses from [`lab.env`](../lab.env). Built artifacts go to `build/` at the repository root.
