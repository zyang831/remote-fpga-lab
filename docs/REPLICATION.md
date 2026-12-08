# Replicating the remote FPGA lab

Start here. This page gives the build order, the checks that tell you each part works, and the scripts behind the paper's numbers. Each step names the guide that has the details. Open a guide only when a step sends you there.

Part 1 takes several days, most of it unattended builds. Part 2 takes about a day.

## How the work is split

```mermaid
flowchart LR
    A[1. Fabric design<br>.core.rbf + .dtbo] --> B[2. SD image]
    B --> C[3. Runtime and<br>inference server]
    C --> D[4. Models]
    D --> E[5. Board services]
    E --> F[6. Mender + Tailscale]
    F --> G{Part 1 checks}
    G --> H[7. Lab backend<br>and web UI]
    H --> I[Measurements]
```

- **Part 1: CoreDLA and remote programming.** The board runs CoreDLA inference. It accepts new bitstreams and models over the network through Mender. Part 1 ends with the six [Part 1 checks](#part-1-checks).
- **Part 2 (optional): the remote lab.** The lab backend, the web UI, the camera live view and the paper's measurements. Part 2 needs a working Part 1.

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

1. **Fabric design.** Follow [1-01-fabric-coredla-runbook](guides/1-coredla-bringup/1-01-fabric-coredla-runbook.md), Phase 1. Take the Terasic GHRD, add the CoreDLA IP (architecture `AGX5_Small_NoSoftmax`, no camera) and the mSGDMA, and compile in Quartus.
   - Output: a `*.core.rbf` and a device-tree overlay `.dtbo`. The overlay sources are `2-remote-lab/04-board-services/overlay_*.dts`.
   - The camera design (`AGX5_Small_k16c16_sb20480`, `1-coredla-bringup/01-hardware/scripts/add_camera_*.tcl`, `1-coredla-bringup/01-hardware/custom_ip/`) belongs to Part 2.
   - The hashes of our builds are in [NOT_INCLUDED.md](NOT_INCLUDED.md).
2. **SD image.** Follow [1-02a-sdcard-image-guide](guides/1-coredla-bringup/1-02a-sdcard-image-guide.md). It uses these sources:
   - kernel patches: `1-coredla-bringup/02-sdcard-image/patches/`
   - mSGDMA user-IO kernel module: `1-coredla-bringup/02-sdcard-image/kernel-module/`
   - U-Boot scripts: `1-coredla-bringup/02-sdcard-image/boot/`
3. **Runtime and inference server.**
   1. Build the SDK with [1-03b-yocto-sdk-build](guides/1-coredla-bringup/1-03b-yocto-sdk-build.md).
   2. Cross-build the runtime with [1-03a-runtime-build](guides/1-coredla-bringup/1-03a-runtime-build.md).
   3. Run `2-remote-lab/01-dla-server/build.sh` to cross-compile the inference server. It needs the runtime from step 3.2.

   The MMD patch to the vendor runtime is not published. Apply the change that [1-01-fabric-coredla-runbook](guides/1-coredla-bringup/1-01-fabric-coredla-runbook.md) Phase 3 describes under "MMD: no device".
4. **Models.** `2-remote-lab/02-models/fruit-v1` and `2-remote-lab/02-models/flag` hold the OpenVINO IR (ResNet-18 weights) and `categories.txt`. Fruit has 15 classes and flag has 31.
   1. Compile each model for the DLA with `2-remote-lab/03-training/compile.sh <name>`. Use the architecture of your step 1 design (`AGX5_Small_NoSoftmax`). The paper's camera board used `AGX5_Small_k16c16_sb20480` (Part 2).
   2. Package it with `2-remote-lab/05-ota-artifacts/build-model.sh <name>`. The package goes to `build/`.

   To train your own model, see [`2-remote-lab/03-training/README.md`](../2-remote-lab/03-training/README.md).
5. **Board services.** Build the three compiled files and run `board_setup.sh` on the board, as [`2-remote-lab/04-board-services/README.md`](../2-remote-lab/04-board-services/README.md) describes. It installs:
   - services `coredla-fpga`, `dla-server`, `dla-watchdog`
   - Mender update modules `coredla-model`, `coredla-runtime`, `fpga-reconfig`
   - `mender.conf`: set your server URL.
6. **Mender and Tailscale.** Follow [2-05-mender-ota-tailscale](guides/2-remote-lab/2-05-mender-ota-tailscale.md) Parts 1 to 3: the server, the client configuration and the Tailscale auth keys. Then deploy the first packages with `2-remote-lab/05-ota-artifacts/deploy.sh` and `build-model.sh`.

### Board network

The board needs internet access for package installs and Tailscale. Use one of these:

- **USB Wi-Fi dongle (AIC8800D80).** Follow the "Quick path" in [2-04b-board-network-wifi](guides/2-remote-lab/2-04b-board-network-wifi.md). We verified this path end to end.
- **Ethernet** to a router with DHCP. We did not verify this in the end-to-end run.

## Part 1 checks

Part 1 is replicated when all six checks pass. You can compare your build hashes with [NOT_INCLUDED.md](NOT_INCLUDED.md), but a different hash is not a failure.

1. **Boot.** The serial console reaches a login prompt. The DLA overlay is applied and the DLA `/dev/uio*` devices exist.
2. **Runtime.** `dla_benchmark` completes on the board as in [1-01-fabric-coredla-runbook](guides/1-coredla-bringup/1-01-fabric-coredla-runbook.md) Phase 4. It reports an IP clock of about 100 MHz.
3. **Inference.** Make the flag model live. Run `2-remote-lab/07-evidence/analyze_flags.py board`, then `compare` against `2-remote-lab/07-evidence/data/D5-flag/board.csv`.
   - Pass: top-1 agreement of at least 108/110, and top-1 accuracy of 0.718 ± 0.02.
4. **Remote model change.** Deploy the flag model (`coredla-model`) through Mender to a board that runs fruit. The deployment succeeds and the board's live model becomes flag.
5. **Remote bitstream change.** Deploy a GHRD-derived design through Mender (`fpga-reconfig`), then deploy the CoreDLA design again. Both deployments succeed, and check 3 passes again afterwards.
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
- A model switch in the web UI finishes in about 25-30 s on a direct link. Our median was 27.2 s (n=40, see `2-remote-lab/07-evidence/data/D2b-summary.md`).

### Reproduce the measurements

`2-remote-lab/07-evidence/` holds the scripts, our per-run CSVs and the summaries (`data/`). Its [README](../2-remote-lab/07-evidence/README.md) lists every experiment.

Before you run a script:

1. Start the backend and make fruit the live model.
2. Use Python 3.12 with `requests`. The scripts that talk to Mender (`run_D4.py`, `run_D8.py`) also import `httpx`: run them with the backend's virtualenv Python.
3. For scripts that stop services or restore the board, set `BOARD_SUDO` to the board's sudo password. It is never stored.
4. Put your own bitstreams in `BITSTREAM_DIR` (`build/1-bitstream/` by default, see `lab.env`).

Run the scripts from `2-remote-lab/07-evidence/`.

| experiment | script | our results |
|---|---|---|
| environment and board-PC clock offset | `harness.py env`, `harness.py offset` | `data/env.md` |
| model switch (40, fruit/flag) and bitstream (24, 6 designs), 1 s gaps (phase-locked to the 5 s poll) | `run_D2.py model 40`, `run_D2.py bit 24` | `data/D2-*` |
| same, random 0-5 s gaps (the series the paper reports) | `run_D2b.py bit 24`, `run_D2b.py model 40` | `data/D2b-*`, `data/D2b-summary.md`, `data/D2b-journal-follow.txt` |
| stage breakdown (10 per type) | `run_D3.py model 10`, `run_D3.py bit 10`, `analyze_D3.py` | `data/D3-*`, `data/D3-summary.md` |
| upload rejection matrix | `run_D4.py all 3` | `data/D4-matrix`, `data/D4-summary.md` |
| flag mismatches, board vs CPU | `analyze_flags.py board\|cpu\|compare` (images in `2-remote-lab/03-training/flag-images`) | `data/D5-flag` |
| CPU baseline on the board | `cpu_bench/` (cross-compile with the Yocto SDK), `run_D6.py 150` | `data/D6-cpu*`, `data/D6-resources` |
| CoreDLA latency, same method | `dla_bench/` (cross-compile like `cpu_bench`), `run_D6dla.py 150` | `data/D6-dla-*`, `data/D6-dla-summary.md` |
| fruit board-vs-CPU labels (50 images) | `analyze_flags.py cpu\|board\|compare --set fruit` (writes fixed file names; move the output aside) | `data/D5-fruit` |
| failure repeats (graph cut, release, stalled download) | `run_D8.py cut 5`, `run_D8.py release 10`, `run_D8.py stall 90` | `data/D8-*`, `data/D8-summary.md` |
| video bandwidth | `run_D10.py 30` | `data/D10-*` |
| server load (simulated devices) | `run_D12.py` | `data/D12-load`, `data/D12-summary.md` |
| Wi-Fi series (webcam unplugged, eduroam), random 0-5 s gaps | `SERIES=D14-wifi run_D2b.py model 20`, `bit 18`; `net_probe.py` | `data/D14-wifi-*`, `data/D14-summary.md` |
| own-model upload to live (n=10) | `run_D15.py 10` | `data/D15-ownmodel`, `data/D15-summary.md` (`D15-aborted`: duplicate launch, 2 rows, excluded) |
| network probe (ping, throughput) | `net_probe.py <label> <addr>` | `data/D1-net/probe.csv` (address redacted) |
| station cost | by hand (prices as reported by the author, no receipts) | `data/D9-cost.csv`, `data/D9-summary.md` |
| graph-cut recovery times | from `run_D8.py cut 5` phase logs | `data/D8-recovery/graphcut_recovery.csv` |
| crash loop: restarts per day, first-crash and repair journal excerpts | `journalctl -u dla-server` on the board | `data/dla-server-restarts-per-day.txt`, `data/journal-first-crash-2026-10-03.txt`, `data/journal-repair-2026-10-15.txt`, `data/post-repair-journal-check.txt` |

Notes:

- `run_D8.py stall` needs `sudo tc` on the lab PC interface that faces the board. It removes the throttle when it exits.
- Your numbers will differ with the network, the board and the Mender poll interval (5 s here). Compare medians and ranges, not single runs.
- The earlier single-trial figures are in [2-07-paper-results-reference](guides/2-remote-lab/2-07-paper-results-reference.md).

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
