# Replicating the remote FPGA lab

Start here. This page gives the build order, the checks that tell you each part works, and the scripts behind our reported numbers. Each step names the guide that has the details. Open a guide only when a step sends you there.

Part 1 takes several days, most of it unattended builds. Part 2 takes about a day.

## Setup path

Do [0-1-prerequisites](guides/0-setup/0-1-prerequisites.md) and [0-2-lab-pc-tools](guides/0-setup/0-2-lab-pc-tools.md) first. Then start the two long builds of Part 1 (lanes A and B in the build-order table). While they run, do [0-3-mender-server-backend](guides/0-setup/0-3-mender-server-backend.md), [0-4-board](guides/0-setup/0-4-board.md) section A and the model compiles (step 4.1). Sections B (Wi-Fi and SSH) and C (Tailscale) of 0-4 belong to step 3b below, because they need the kernel built in step 3.

Then follow this page from "Part 1: build order":

- **CoreDLA bring-up:** steps 1 to 3, step 3b, and checks 1 and 2. This needs no Mender and no models.
- **Models and remote updates:** steps 4 to 6 and checks 3 to 6.

To have an agent do this, see [AGENT_SETUP.md](AGENT_SETUP.md).

## How the work is split

```mermaid
flowchart LR
    A[1. Fabric design<br>.core.rbf + .dtbo]
    C[2. Runtime and<br>inference server] --> B[3. SD image]
    A --> D[4. Models]
    B --> E[5. Board services]
    D --> E
    E --> F[6. Mender + Tailscale]
    F --> G{Part 1 checks}
    G --> H[7. Lab backend<br>and web UI]
    H --> I[Measurements]
```

- **Part 1: CoreDLA and remote programming.** The board runs CoreDLA inference. It accepts new bitstreams and models over the network through Mender. Part 1 ends with the six [Part 1 checks](#part-1-checks).
- **Part 2 (optional): the remote lab.** The lab backend, the web UI, the camera live view and the measurements. Part 2 needs a working Part 1.

The repository uses the same split. `1-coredla-bringup/` holds the sources for steps 1 and 2. `2-remote-lab/` holds everything after that. Terms are defined in the [glossary](GLOSSARY.md).

## What you need

**Hardware**

- Terasic DE25-Nano board (Agilex 5).
- microSD card, 32 GB or larger.
- A lab PC. We used an i9-14900K with 62 GB RAM and Ubuntu 24.04.
- A network uplink for the board. See [Board network](#board-network).
- For Part 2 only: a USB or MIPI camera, as in the guides.

**Licensed tools you get yourself**

- Quartus Prime Pro 25.3.1.
- Altera FPGA AI Suite 2025.3.1. It includes the OpenVINO 2024.6 runtime and the Yocto SDK recipe.
- The Terasic DE25-Nano resource package.

**Public tools**

- Mender server and client 5.1.0, Tailscale, Docker, Python 3.12.

The versions we measured are in [`env.md`](../2-remote-lab/07-evidence/data/env.md).

**Files not in this repository.** Bitstreams, compiled graphs, the vendor runtime and the base SD image cannot be published. [NOT_INCLUDED.md](NOT_INCLUDED.md) lists each one with its hash, where to put it, and how to rebuild it.

## Set up the lab PC settings once

Host-side scripts read shared settings from [`lab.env`](../lab.env) at the repository root. It holds the board's SSH address, the backend URL, the vendor tool paths, and the paths of the files you build yourself.

1. Open `lab.env` and check each path against your machine.
2. To change a value without editing the file, set it in your shell. A value already in the environment wins. For example:

   ```bash
   export BOARD_SSH=terasic@192.168.1.50
   ```

Secrets do not go in `lab.env`. See [Secrets and local settings](#secrets-and-local-settings).

## Part 1: build order

The steps are in dependency order. The two long builds (lanes A and B) do not depend on each other. Start both as soon as 0-2 passes, and do the short tasks while they run. The SD image does not need the fabric design: the bitstream reaches the board later, through `board_setup.sh` and the bring-up.

| lane | steps | waits for |
|---|---|---|
| lane A | 1 Fabric design (Quartus, hours) | 0-2 |
| lane B | 2.1 Yocto SDK, then 2.2 runtime, 2.3 inference server | 0-2 |
| while lanes A and B run | [0-3-mender-server-backend](guides/0-setup/0-3-mender-server-backend.md), [0-4-board](guides/0-setup/0-4-board.md) section A, 4.1 compile models | 0-2 |
| after lane B | 3 SD image, then 3b board network | step 2 (`app/` payload) |
| after lane A and 3b | bring-up: load the fabric from step 1, run checks 1 and 2 | steps 1 and 3b |
| after lane A | 4.2 package models | step 1 (`.core.rbf`) |
| after the bring-up | 5 board services, 6 Mender, checks 3 to 6 | steps 3b and 4, 0-3 |


1. **Fabric design.** Follow [1-01-fabric-coredla-runbook](guides/1-coredla-bringup/1-01-fabric-coredla-runbook.md), Phase 1. Take the Terasic GHRD, add the CoreDLA IP (architecture `AGX5_Small_NoSoftmax`, no camera) and the mSGDMA, and compile in Quartus.
   - Output: a `*.core.rbf` and a device-tree overlay `.dtbo`. The overlay sources are `2-remote-lab/04-board-services/overlay_*.dts`.
   - The camera design (`AGX5_Small_k16c16_sb20480`, `1-coredla-bringup/01-hardware/scripts/add_camera_*.tcl`, `1-coredla-bringup/01-hardware/custom_ip/`) belongs to Part 2.
   - The hashes of our builds are in [NOT_INCLUDED.md](NOT_INCLUDED.md).
2. **Runtime and inference server.** Start 2.1 (the SDK) at the same time as step 1: it takes hours and does not depend on the fabric design.
   1. Build the SDK with [1-02a-yocto-sdk-build](guides/1-coredla-bringup/1-02a-yocto-sdk-build.md).
   2. Cross-build the runtime with [1-02b-runtime-build](guides/1-coredla-bringup/1-02b-runtime-build.md).
   3. Run `2-remote-lab/01-dla-server/build.sh` to cross-compile the inference server. It needs the runtime from step 2.2. On its first run it downloads Ubuntu 22.04's arm64 `libjpeg.so.8` (pinned and hash-checked) into `build/runtime-libs/`.

   The MMD patch to the vendor runtime is not published. Apply the change that [1-01-fabric-coredla-runbook](guides/1-coredla-bringup/1-01-fabric-coredla-runbook.md) Phase 3 step 9 ("Patch four files") describes, before you build the runtime in 2.2.
3. **SD image.** It needs the `app/` runtime payload from step 2. Follow [1-03a-sdcard-image-guide](guides/1-coredla-bringup/1-03a-sdcard-image-guide.md). It uses these sources:
   - kernel patches: `1-coredla-bringup/02-sdcard-image/patches/`
   - mSGDMA user-IO kernel module: `1-coredla-bringup/02-sdcard-image/kernel-module/`
   - U-Boot scripts: `1-coredla-bringup/02-sdcard-image/boot/`

   The image boots without a bitstream: its boot script loads `golden_top.core.rbf` from the FAT partition when one is there, and the image keeps `altera_msgdma` from autoloading until the fabric is up. The bring-up (1-01 Phase 3 steps 14-22) puts the step 1 bitstream on the FAT partition.

   **3b. Board network and SSH.** Flash the card, then boot the board from it. Then follow [0-4-board](guides/0-setup/0-4-board.md) sections B and C. Section B builds `aicpkg.tgz` from the kernel tree of step 3 and runs the serial bootstrap script. Section C joins the board to Tailscale as `coredla` (recommended, and the way we tested). Later steps and the checks copy files to the board over SSH.
4. **Models.** `2-remote-lab/02-models/fruit-v1` and `2-remote-lab/02-models/flag` hold the OpenVINO IR (ResNet-18 weights) and `categories.txt`. Fruit has 15 classes and flag has 31.
   1. Compile each model for the DLA with `2-remote-lab/03-training/compile.sh <name>`. It needs only the AI Suite and the architecture file, so run it while lanes A and B build. The default `DLA_ARCH` in `lab.env` is the AI Suite's `AGX5_Small_NoSoftmax.arch`, the architecture of the step 1 design. Our camera board used `AGX5_Small_k16c16_sb20480` (Part 2).
   2. Package it with `2-remote-lab/05-ota-artifacts/build-model.sh <name>`. This needs `graph.bin`, the bitstream from step 1 (set `DLA_RBF` to its `output_files/golden_top.core.rbf`: the default in `lab.env` names the Part 2 camera design), `overlay_dla.dtbo` (the `dtc` command is in [`04-board-services/README.md`](../2-remote-lab/04-board-services/README.md)) and `mender-artifact`. The script names the first file it cannot find.

   **Check:** a `coredla-model-<name>-*.mender` file appears in `build/` at the repository root. The backend reads its model list from these files.

   To train your own model, see [`2-remote-lab/03-training/README.md`](../2-remote-lab/03-training/README.md).
5. **Board services.** Build the three compiled files and run `board_setup.sh` on the board, as [`2-remote-lab/04-board-services/README.md`](../2-remote-lab/04-board-services/README.md) describes. It installs:
   - services `coredla-fpga`, `dla-server`, `dla-watchdog`
   - Mender update modules `coredla-model`, `coredla-runtime`, `fpga-reconfig`
   - `mender.conf`: your server URL, from `MENDER_URL` when you run it (the README shows the command).

   Do it after the bring-up: `board_setup.sh` takes the boot bitstream from the FAT partition, where 1-01 Phase 3 step 14 puts it.
6. **Mender.** The server runs since [0-3-mender-server-backend](guides/0-setup/0-3-mender-server-backend.md), and the board is on Tailscale since step 3b.
   1. Accept the device in the Mender web UI ([2-05-mender-ota-tailscale](guides/2-remote-lab/2-05-mender-ota-tailscale.md) section 2.5).
   2. Copy its ID into `DEVICE_ID` in `2-remote-lab/06-backend/lab-backend.env`, then restart the backend.
   3. Run the end-to-end checks in 2-05 Part 3.
   4. Deploy the first packages: the runtime, then the fruit model. `dla-server` starts once both are on the board.

      ```bash
      2-remote-lab/05-ota-artifacts/build-runtime.sh        # pulls the runtime libraries from the board's ~/app once
      2-remote-lab/05-ota-artifacts/mender-deploy.sh build/coredla-runtime-*.mender
      2-remote-lab/05-ota-artifacts/mender-deploy.sh build/coredla-model-fruit-*.mender
      ```

      Each deployment takes 1-3 minutes over Tailscale. `ssh terasic@coredla 'head -1 /var/lib/dla/model/name'` then prints `fruit`.

### Board network

The board needs internet access for package installs and Tailscale. The USB Wi-Fi dongle (AIC8800D80) is the path we verified end to end. [0-4-board](guides/0-setup/0-4-board.md) section B sets it up. Ethernet to a router with DHCP also works in principle. We did not verify it in the end-to-end run.

When the board and the lab PC are on different networks, Tailscale often relays their traffic (`tailscale ping` says `via DERP`). Everything works, but each Mender download is slower: a model switch then takes about 40-130 s instead of 25-30 s, depending on the relay and on both uplinks.

## Part 1 checks

Part 1 is replicated when all six checks pass. Checks 1 and 2 are the CoreDLA bring-up. Checks 3 to 6 need the models and Mender (steps 4 to 6). You can compare your build hashes with [NOT_INCLUDED.md](NOT_INCLUDED.md), but a different hash is not a failure.

1. **Boot.** The serial console reaches a login prompt. The DLA overlay is applied and the DLA `/dev/uio*` devices exist.
2. **Runtime.** `dla_benchmark` completes on the board as in [1-01-fabric-coredla-runbook](guides/1-coredla-bringup/1-01-fabric-coredla-runbook.md) Phase 4. It reports an IP clock of about 100 MHz.
3. **Remote model change.** Deploy the flag model (`coredla-model`) through Mender to a board that runs fruit. The deployment succeeds and the board's live model becomes flag.
4. **Inference.** With flag live from check 3, send the 110 flag images in `2-remote-lab/03-training/flag-images/` through the board and compare its labels with ours. `--out` keeps our published results in `data/D5-flag/` unchanged:

   ```bash
   cd 2-remote-lab/07-evidence
   PY=../06-backend/.venv/bin/python               # needs only Pillow
   $PY analyze_flags.py board --out ~/lab-runs/D5-flag            # about 5 min
   $PY analyze_flags.py compare ~/lab-runs/D5-flag/board.csv data/D5-flag/board.csv --out ~/lab-runs/D5-flag
   ```

   - Pass: top-1 agreement of at least 108/110 (`mismatches` at most 2), and top-1 accuracy of 0.718 ± 0.02. In our replication run the board's file matched ours byte for byte.
5. **Remote bitstream change.** Deploy the stock GHRD through Mender (`fpga-reconfig`), then deploy the CoreDLA design again. Both deployments succeed, and check 4 passes again afterwards.
   - Build the GHRD bitstream yourself: compile the unmodified GHRD from the Terasic resource package with Quartus 25.3.1, the same way as step 1 but without adding the DLA (1-01 Phase 1 steps 2, 14, 19 and 22). Our build is bit-identical to `ghrd.core.rbf` in [NOT_INCLUDED.md](NOT_INCLUDED.md). Do not use the prebuilt `output_file.core.rbf` in the resource package: the board rejects it (`timeout waiting for RECONFIG_COMPLETED`), because it does not match the periphery image of your step 1 build. Mender then reports a failure and rolls the board back to CoreDLA.
   - Commands, from the repository root:

     ```bash
     dtc -@ -I dts -O dtb -o 2-remote-lab/04-board-services/overlay_ghrd.dtbo 2-remote-lab/04-board-services/overlay_ghrd.dts
     2-remote-lab/05-ota-artifacts/deploy.sh <GHRD project>/output_files/golden_top.core.rbf 2-remote-lab/04-board-services/overlay_ghrd.dtbo
     2-remote-lab/05-ota-artifacts/mender-deploy.sh coredla-model-flag-<hash>   # CoreDLA again: a model deployment reprograms the fabric
     ```

   - With the GHRD live, `/dev/uio0` is gone and `dla-server` is stopped. After the flag deployment both are back.
6. **Stability.** `systemctl is-active dla-server` reports `active` and stays active for 10 minutes. The board also appears as a device in Mender.

   If `dla-server` restarts about every 49 s with "inference on FPGA did not complete": redeploy the model. This also reprograms the fabric, and it fixed the problem for us. We did not isolate the cause. The journal excerpts are in `2-remote-lab/07-evidence/data/journal-*.txt`.

## Part 2 (optional): lab backend and cameras

7. **Lab backend.** The backend runs from the repository, in `2-remote-lab/06-backend/`.
   1. Create the virtualenv and install the requirements:

      ```bash
      cd 2-remote-lab/06-backend
      python3.12 -m venv .venv
      .venv/bin/pip install -r requirements.txt
      ```

   2. Copy `lab-backend.env.example` to `lab-backend.env`. Fill in the Mender URL, account, password and device ID. Set the file mode to 600.
   3. Run the tests:

      ```bash
      .venv/bin/python test_main.py
      ```

   4. Replace `<repo>` and `<user>` in `lab-backend.service`, then install it as a systemd unit.

   The backend serves the web UI on port 8000.

**Checks**

- `curl localhost:8000/session/model` returns the model name and categories.
- A model switch in the web UI finishes in about 25-30 s on a direct link. Our median was 27.2 s (n=40, see `2-remote-lab/07-evidence/data/D2b-summary.md`). Over a Tailscale relay (see [Board network](#board-network)) expect about 40-130 s: our two replication runs measured medians of 112.6 s and 47.9 s (n=5 each).

### Reproduce the measurements

`2-remote-lab/07-evidence/` holds the scripts, our per-run CSVs and the summaries (`data/`). Its [README](../2-remote-lab/07-evidence/README.md) lists every experiment.

Before you run a script:

1. Start the backend and make fruit the live model.
2. Set `DATA_DIR` to a folder of your own (`export DATA_DIR=~/lab-runs`). The scripts write their results there; without it they overwrite our published files in `data/`. Then run `python3 harness.py env` once: the run scripts read `$DATA_DIR/env.md`.
3. Use Python 3.12 with `requests` (Ubuntu: `sudo apt install python3-requests`). The scripts that talk to Mender (`run_D4.py`, `run_D8.py`) also import `httpx`: run them with the backend's virtualenv Python.
4. For scripts that stop services or restore the board, set `BOARD_SUDO` to the board's sudo password. It is never stored.
5. Put your own bitstreams in `BITSTREAM_DIR` (`build/1-bitstream/` by default, see `lab.env`).

Run the scripts from `2-remote-lab/07-evidence/`.

| experiment | script | our results |
|---|---|---|
| environment and board-PC clock offset | `harness.py env`, `harness.py offset` | `data/env.md` |
| model switch (40, fruit/flag) and bitstream (24, 6 designs), 1 s gaps (phase-locked to the 5 s poll) | `run_D2.py model 40`, `run_D2.py bit 24` | `data/D2-*` |
| same, random 0-5 s gaps (the reported series) | `run_D2b.py bit 24`, `run_D2b.py model 40` | `data/D2b-*`, `data/D2b-summary.md`, `data/D2b-journal-follow.txt` |
| stage breakdown (10 per type) | `run_D3.py model 10`, `run_D3.py bit 10`, `analyze_D3.py` | `data/D3-*`, `data/D3-summary.md` |
| upload rejection matrix | `run_D4.py all 3` | `data/D4-matrix`, `data/D4-summary.md` |
| flag mismatches, board vs CPU | `analyze_flags.py board\|cpu\|compare` (images in `2-remote-lab/03-training/flag-images`) | `data/D5-flag` |
| CPU baseline on the board | `cpu_bench/` (cross-compile with the Yocto SDK), `run_D6.py 150` | `data/D6-cpu*`, `data/D6-resources` |
| CoreDLA latency, same method | `dla_bench/` (cross-compile like `cpu_bench`), `run_D6dla.py 150` | `data/D6-dla-*`, `data/D6-dla-summary.md` |
| fruit board-vs-CPU labels (50 images) | `analyze_flags.py cpu\|board\|compare --set fruit` (images in `demo-images/fruit`, made by `03-training/get_fruit.py`) | `data/D5-fruit` |
| failure repeats (graph cut, release, stalled download) | `run_D8.py cut 5`, `run_D8.py release 10`, `run_D8.py stall 90` | `data/D8-*`, `data/D8-summary.md` |
| video bandwidth | `run_D10.py 30` | `data/D10-*` |
| server load (simulated devices) | `run_D12.py` | `data/D12-load`, `data/D12-summary.md` |
| Wi-Fi series (webcam unplugged, eduroam), random 0-5 s gaps | `SERIES=D14-wifi run_D2b.py model 20`, `bit 18`; `net_probe.py` | `data/D14-wifi-*`, `data/D14-summary.md` |
| own-model upload to live (n=10) | `run_D15.py 10` | `data/D15-ownmodel`, `data/D15-summary.md` (`D15-aborted`: duplicate launch, 2 rows, excluded) |
| network probe (ping, throughput) | `net_probe.py <label> <addr>` | `data/D1-net/probe.csv` (address redacted) |
| station cost | by hand (our purchase prices) | `data/D9-cost.csv`, `data/D9-summary.md` |
| graph-cut recovery times | from `run_D8.py cut 5` phase logs | `data/D8-recovery/graphcut_recovery.csv` |
| crash loop: restarts per day, first-crash and repair journal excerpts | `journalctl -u dla-server` on the board | `data/dla-server-restarts-per-day.txt`, `data/journal-first-crash-2026-10-03.txt`, `data/journal-repair-2026-10-15.txt`, `data/post-repair-journal-check.txt` |

Notes:

- `run_D8.py stall` needs `sudo tc` on the lab PC interface that faces the board. It removes the throttle when it exits.
- Your numbers will differ with the network, the board and the Mender poll interval (5 s here). Compare medians and ranges, not single runs.
- The earlier single-trial figures are in [2-07-measurement-results-reference](guides/2-remote-lab/2-07-measurement-results-reference.md).

## Secrets and local settings

None of these are in the repository.

- `2-remote-lab/06-backend/lab-backend.env`: the Mender URL, account, password and device ID. The template is `lab-backend.env.example`. The OTA scripts in `2-remote-lab/05-ota-artifacts/` read the same file.
- Board account password: the guides use the placeholder `<BOARD_PASSWORD>`. Our board image shipped with a weak default. Set your own and use SSH keys.
- Tailscale auth key and Mender admin credentials: create them in your own consoles, as [2-05-mender-ota-tailscale](guides/2-remote-lab/2-05-mender-ota-tailscale.md) shows. Never commit them.
- Wi-Fi and eduroam credentials in [2-04b-board-network-wifi](guides/2-remote-lab/2-04b-board-network-wifi.md) are placeholders.
- Our tailnet host names and IPs were replaced by `mender.example.ts.net` and `<TAILNET-IP>`.

## Known gaps

- The compiled graphs, bitstreams, runtime libraries, architecture file and base SD image are not published ([NOT_INCLUDED.md](NOT_INCLUDED.md)). Steps 1-3 need your licences and several hours of builds.
- The MMD patch to the vendor runtime is described, not published.
- Raw board logs from the measurement runs are not published, because they contain network identifiers. The per-run CSVs and the two journal excerpts around the crash loop are published.
- The own-model upload series (n=10, 3 October), the JTAG baseline and the notebook scores exist only as dated notes in `2-remote-lab/07-evidence/data/MEASURE_VI.md`, not as per-run logs.
