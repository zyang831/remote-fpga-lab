# Remote FPGA lab: OTA-updated CoreDLA classifier on a DE25-Nano

Code, configuration, models, data and measurement scripts for the paper's remote FPGA lab: a Terasic DE25-Nano board that students reprogram (bitstreams) and retrain (classifier models) over the network through Mender OTA updates, with a FastAPI lab backend and web UI.

**Start with [`docs/REPLICATION.md`](docs/REPLICATION.md).** Files that cannot be published (bitstreams, compiled graphs, vendor runtime, base SD image) are listed with hashes in [`docs/NOT_INCLUDED.md`](docs/NOT_INCLUDED.md), each with a rebuild path.

| folder | contents |
|---|---|
| `1-coredla-bringup/` | **Stage 1: CoreDLA bring-up.** Takes a Terasic DE25-Nano from nothing to a successful `dla_benchmark` run on the board. |
| `1-coredla-bringup/01-hardware/` | Quartus/Platform Designer tcl scripts and our custom IP (MIPI front end, msgDMA wiring); the Terasic GHRD base is obtained separately |
| `1-coredla-bringup/02-sdcard-image/` | SD image scripts, mSGDMA kernel module, kernel/u-boot patches |
| `2-remote-lab/` | **Stage 2: OTA and the remote lab.** Inference server, models, Mender OTA, lab backend and the paper's measurements, built on stage 1. |
| `2-remote-lab/01-dla-server/` | inference server source (C++, OpenVINO + CoreDLA) |
| `2-remote-lab/02-models/` | ResNet-18 OpenVINO IR (fruit, flag) and category lists |
| `2-remote-lab/03-training/` | training scripts and flag test images with per-image licences (`flag-images/`) |
| `2-remote-lab/04-board-services/` | systemd units, Mender update modules, overlay sources, board setup |
| `2-remote-lab/05-ota-artifacts/` | build/deploy helpers for Mender artifacts |
| `2-remote-lab/06-backend/` | lab backend (FastAPI, queue, Mender client, upload checks), web UI, tests, env template |
| `2-remote-lab/07-evidence/` | measurement harness, run scripts and per-run CSVs behind the paper's tables |
| `docs/` | replication guides (`docs/guides/`), index in `docs/README.md`; design notes in `docs/archive/` |

Licence: MIT for our code (`LICENSE`). Third-party material keeps its own licence (kernel module BSD-3-Clause, Linux patches GPL-2.0, flag images per `2-remote-lab/03-training/flag-images/SOURCES.md`, models derived from torchvision ResNet-18 weights). Not affiliated with or endorsed by Terasic, Altera or Mender; names are trademarks of their owners.

Paper-version snapshot: see `SNAPSHOT.md`.
