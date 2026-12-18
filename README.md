# Remote FPGA lab: OTA-updated CoreDLA classifier on a DE25-Nano

This repository holds the code, configuration, models, data and measurement scripts for a remote FPGA lab. Students reprogram a Terasic DE25-Nano board with their own bitstreams, and retrain its image classifier, over the network. Each change reaches the board as a Mender OTA update. A FastAPI lab backend and a web UI run the sessions.

**Start with [`docs/REPLICATION.md`](docs/REPLICATION.md).** It gives the build order and the checks. To let an AI agent do the setup, see [`docs/AGENT_SETUP.md`](docs/AGENT_SETUP.md).

Some files cannot be published: bitstreams, compiled graphs, the vendor runtime and the base SD image. [`docs/NOT_INCLUDED.md`](docs/NOT_INCLUDED.md) lists them with hashes and tells you how to rebuild each one.

## Folders

| folder | contents |
|---|---|
| `1-coredla-bringup/` | **Part 1: CoreDLA bring-up.** Takes the board from nothing to a successful `dla_benchmark` run. |
| `1-coredla-bringup/01-hardware/` | Quartus and Platform Designer Tcl scripts, and our custom IP (MIPI front end, msgDMA wiring). You get the Terasic GHRD base separately. |
| `1-coredla-bringup/02-sdcard-image/` | SD image scripts, the mSGDMA kernel module, kernel and U-Boot patches |
| `2-remote-lab/` | **Part 2: OTA and the remote lab.** Built on Part 1. |
| `2-remote-lab/01-dla-server/` | inference server source (C++, OpenVINO and CoreDLA) |
| `2-remote-lab/02-models/` | ResNet-18 OpenVINO IR for the fruit and flag models, with category lists |
| `2-remote-lab/03-training/` | training scripts, and flag test images with per-image licences (`flag-images/`) |
| `2-remote-lab/04-board-services/` | systemd units, Mender update modules, overlay sources, board setup |
| `2-remote-lab/05-ota-artifacts/` | scripts that build and deploy Mender artifacts |
| `2-remote-lab/06-backend/` | lab backend (FastAPI, queue, Mender client, upload checks), web UI, tests, env template |
| `2-remote-lab/07-evidence/` | measurement harness, run scripts and the per-run CSVs behind the reported results |
| `docs/` | replication guides (`docs/guides/`, index in `docs/README.md`) and design notes (`docs/archive/`) |
| `lab.env` | host paths and addresses that the scripts read. Edit it once for your lab PC. |

Each folder has its own README.

## Licence

Our code is MIT (`LICENSE`). Third-party material keeps its own licence:

- kernel module: BSD-3-Clause
- Linux patches: GPL-2.0
- flag images: per `2-remote-lab/03-training/flag-images/SOURCES.md`
- models: derived from the torchvision ResNet-18 weights

This project is not affiliated with or endorsed by Terasic or Mender. The names are trademarks of their owners.

The snapshot and the old folder names are in [`SNAPSHOT.md`](SNAPSHOT.md).
