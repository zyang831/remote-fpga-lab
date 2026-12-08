# Replicating the remote FPGA lab

Start here. Details live in `docs/guides/`, numbered in build order (index: `docs/README.md`). Files that cannot be published are listed with hashes in `NOT_INCLUDED.md`; every such file has a rebuild path below. Secrets are never in this repository: see "Secrets".

Repository folders follow the same split: `1-coredla-bringup/` holds the sources for steps 1-2 and ends at check 2 (`dla_benchmark` runs on the board); `2-remote-lab/` holds everything after it (inference server, models, board services, Mender, lab backend, measurements).

The replication has two parts. Follow them in order; each step lists every guide it uses, and you need no other guide.
- **Part 1: CoreDLA enablement and remote programming.** The board runs CoreDLA inference and accepts new bitstreams and models over the network (Mender OTA). Ends with the checks in section 3.
- **Part 2 (optional): the remote lab with cameras.** Lab backend, web UI, camera live view and the paper's measurements, built on top of Part 1.

## 1. What you need
Hardware: Terasic DE25-Nano (Agilex 5), microSD (32 GB or more), USB or MIPI camera as in the guides (Part 2 only), lab PC (we used an i9-14900K, 62 GB, Ubuntu 24.04), a network uplink for the board (see "Board network" below; the Mender server is reached over Tailscale).
Licensed tools you obtain yourself: Quartus Prime Pro 25.3.1, Altera FPGA AI Suite 2025.3.1 (includes OpenVINO 2024.6 runtime and the Yocto SDK recipe), Terasic DE25-Nano resource package. Public: Mender server and client 5.1.0, Tailscale, Docker, Python 3.12.
Versions measured: see `2-remote-lab/07-evidence/data/env.md`.

## 2. Part 1: build order
1. **Fabric design.** Follow `docs/guides/01-fabric-coredla-runbook.md` Phase 1: take the Terasic GHRD, add the CoreDLA IP (architecture `AGX5_Small_NoSoftmax`, no camera) and the mSGDMA, compile in Quartus. The camera design (`AGX5_Small_k16c16_sb20480` plus `1-coredla-bringup/01-hardware/scripts/add_camera_*.tcl`, `1-coredla-bringup/01-hardware/custom_ip/`) belongs to Part 2. Output: `*.core.rbf` plus device-tree overlay `.dtbo` (sources in `2-remote-lab/04-board-services/overlay_*.dts`). Our design's file hashes: `NOT_INCLUDED.md`.
2. **SD image.** `docs/guides/02a-sdcard-image-guide.md` and `02b-sdcard-bsp-build.md`; kernel patches in `1-coredla-bringup/02-sdcard-image/patches/`, mSGDMA user-IO kernel module in `1-coredla-bringup/02-sdcard-image/kernel-module/`, u-boot scripts in `1-coredla-bringup/02-sdcard-image/boot/`.
3. **Runtime and model compiler.** `03a-runtime-build.md`, `03b-yocto-sdk-build.md`, then `2-remote-lab/01-dla-server/build.sh` (cross-compiles the inference server; needs the runtime package from step 3). The MMD patch against the vendor runtime is not published: apply the change described in RUNBOOK Phase 3 ("MMD: no device").
4. **Models.** `2-remote-lab/02-models/fruit-v1` and `2-remote-lab/02-models/flag` hold the OpenVINO IR (ResNet-18 weights, 16 and 31 classes) and `categories.txt`. Compile to the DLA with the AI Suite compiler for arch `AGX5_Small_NoSoftmax` (the step 1 design), then package with `2-remote-lab/05-ota-artifacts/build-model.sh`. (The paper's camera board used `AGX5_Small_k16c16_sb20480`, see NOT_INCLUDED.md; Part 2.) To train your own: `2-remote-lab/03-training/README.md`, `2-remote-lab/03-training/train.py`, `2-remote-lab/03-training/export.py`.
5. **Board services.** Copy `2-remote-lab/04-board-services/` units and scripts as in `04-board-inference-services.md` and `2-remote-lab/04-board-services/board_setup.sh`: `coredla-fpga`, `dla-server`, `dla-watchdog`, Mender update modules `coredla-model`, `coredla-runtime`, `fpga-reconfig`, `mender.conf` (set your server URL).
6. **Mender + Tailscale.** `docs/guides/06-mender-ota-tailscale.md` Parts 1 to 3 (server, tenant-less open-source setup, client config, Tailscale auth keys). Build the first artifacts with `2-remote-lab/05-ota-artifacts/deploy.sh`, `build-model.sh`.

### Board network
The board needs internet access (package installs, Tailscale). Two ways:
- **USB Wi-Fi dongle (AIC8800D80):** `docs/guides/05-board-network-wifi.md`, "Quick path". This is the path verified end to end.
- **Ethernet** to a router with DHCP. Not verified in the end-to-end run.

## 3. Part 1: checks
Part 1 is replicated when all six pass. Build hashes are compared with `NOT_INCLUDED.md` for information only; a different hash is not a failure.
1. **Boot:** the serial console reaches a login prompt; the DLA overlay is applied and the DLA `/dev/uio*` devices exist.
2. **Runtime:** `dla_benchmark` completes on the board as in RUNBOOK Phase 4 and reports an IP clock of about 100 MHz.
3. **Inference:** with the flag model live, `2-remote-lab/07-evidence/analyze_flags.py board`, then `compare` against `2-remote-lab/07-evidence/data/D5-flag/board.csv`: top-1 agreement at least 108/110, top-1 accuracy 0.718 ± 0.02.
4. **Remote model change:** a Mender deployment of the flag model (`coredla-model`) to a board running fruit succeeds and the board's live model becomes flag.
5. **Remote bitstream change:** a Mender `fpga-reconfig` deployment to a GHRD-derived design and back to the CoreDLA design both succeed; check 3 passes again afterwards.
6. **Stability:** `systemctl is-active dla-server` is active and stays active for 10 minutes (we saw a crash loop every ~49 s, "inference on FPGA did not complete"; redeploying the model, which also reprograms the fabric, fixed it; cause not isolated, see `2-remote-lab/07-evidence/data/journal-*.txt`). The board also shows up as a device in Mender.

## 4. Part 2 (optional): lab backend and cameras
7. **Lab backend.** `2-remote-lab/06-backend/`: Python 3.12 venv, `pip install fastapi uvicorn httpx python-multipart pillow`, copy `lab-backend.env.example` to `lab-backend.env`, fill it, install `lab-backend.service` (edit paths/user). Tests: `pytest 2-remote-lab/06-backend/test_main.py`. Web UI is served by the backend on port 8000.

Checks:
- `curl localhost:8000/session/model` returns the model name and categories.
- A model switch via the web UI finishes in about 25-30 s on a direct link (median 27.2 s, n=40; see `2-remote-lab/07-evidence/data/D2b-summary.md`).

### Reproduce the measurements
`2-remote-lab/07-evidence/` holds the exact scripts and our per-run CSVs and summaries (`2-remote-lab/07-evidence/data/`). Run the scripts from `2-remote-lab/07-evidence/` with the backend up and the board on the fruit classifier. Python 3.12 with `requests`; the scripts that talk to Mender (`run_D4.py`, `run_D8.py`) also import `httpx` from the backend's virtualenv (`PYTHONPATH=<backend venv>/lib/python3.12/site-packages`). Set `BOARD_SUDO` (board sudo password, never stored) for the scripts that stop services or restore the board. Edit the machine-specific paths at the top of each script (`/home/<user>/...`).

| experiment | script | our results |
|---|---|---|
| environment and board-PC clock offset | `harness.py env`, `harness.py offset` | `data/env.md` |
| model switch (40, fruit/flag) and bitstream (24, 6 designs), 1 s gaps (phase-locked to the 5 s poll) | `run_D2.py model 40`, `run_D2.py bit 24` | `data/D2-*` |
| same, random 0-5 s gaps (the series the paper reports) | `run_D2b.py bit 24`, `run_D2b.py model 40` | `data/D2b-*`, `data/D2b-summary.md`, `data/D2b-journal-follow.txt` |
| stage breakdown (10 per type) | `run_D3.py model 10`, `run_D3.py bit 10`, `analyze_D3.py` | `data/D3-*`, `data/D3-summary.md` |
| upload rejection matrix | `run_D4.py all 3` | `data/D4-matrix`, `data/D4-summary.md` |
| flag mismatches, board vs CPU | `analyze_flags.py board|cpu|compare` (images in `2-remote-lab/03-training/flag-images`) | `data/D5-flag` |
| CPU baseline on the board | `cpu_bench/` (cross-compile with the Yocto SDK), `run_D6.py 150` | `data/D6-cpu*`, `data/D6-resources` |
| CoreDLA latency, same method | `dla_bench/` (cross-compile like `cpu_bench`), `run_D6dla.py 150` | `data/D6-dla-*`, `data/D6-dla-summary.md` |
| fruit board-vs-CPU labels (50 images) | `analyze_flags.py cpu|board|compare --set fruit` (writes fixed file names; move the output aside) | `data/D5-fruit` |
| failure repeats (graph cut, release, stalled download) | `run_D8.py cut 5`, `run_D8.py release 10`, `run_D8.py stall 90` | `data/D8-*`, `data/D8-summary.md` |
| video bandwidth | `run_D10.py 30` | `data/D10-*` |
| server load (simulated devices) | `run_D12.py` | `data/D12-load`, `data/D12-summary.md` |
| Wi-Fi series (webcam unplugged, eduroam), random 0-5 s gaps | `SERIES=D14-wifi run_D2b.py model 20`, `bit 18`; `net_probe.py` | `data/D14-wifi-*`, `data/D14-summary.md` |
| own-model upload to live (n=10) | `run_D15.py 10` | `data/D15-ownmodel`, `data/D15-summary.md` (`D15-aborted`: duplicate launch, 2 rows, excluded) |
| network probe (ping, throughput) | `net_probe.py <label> <addr>` | `data/D1-net/probe.csv` (address redacted) |
| station cost | by hand (prices as reported by the author, no receipts) | `data/D9-cost.csv`, `data/D9-summary.md` |
| graph-cut recovery times | from `run_D8.py cut 5` phase logs | `data/D8-recovery/graphcut_recovery.csv` |
| crash loop: restarts per day, first-crash and repair journal excerpts | `journalctl -u dla-server` on the board | `data/dla-server-restarts-per-day.txt`, `data/journal-first-crash-2026-10-03.txt`, `data/journal-repair-2026-10-15.txt`, `data/post-repair-journal-check.txt` |

The bitstream paths in `run_D2.py`/`run_D3.py` point at our `.core.rbf` files; use your own designs (hashes of ours: `NOT_INCLUDED.md`). `run_D8.py stall` needs `sudo tc` on the lab PC's interface to the board and removes the throttle on exit. Expect your numbers to differ with network, board and Mender poll interval (5 s here); compare medians and ranges, not single runs. The earlier single-trial figures are in `docs/guides/07-paper-results-reference.md`.

## 5. Secrets and local settings (not in the repository)
- `2-remote-lab/06-backend/lab-backend.env`: Mender URL, account, password, device ID. Template: `2-remote-lab/06-backend/lab-backend.env.example`.
- Board account password: the guides use a placeholder `<BOARD_PASSWORD>`. Our board image shipped with a weak default; set your own and use SSH keys.
- Tailscale auth key and Mender admin credentials: created in your own consoles (guide shows where); never commit them.
- Wi-Fi/eduroam credentials in `05-board-network-wifi.md` are placeholders.
- Our tailnet host names and IPs were replaced by `mender.example.ts.net` / `<TAILNET-IP>`.

## 6. Known gaps
- The compiled graphs, bitstreams, runtime libraries, architecture file and base SD image are not published (NOT_INCLUDED.md), so steps 1-3 need your licences and several hours of builds.
- The MMD patch to the vendor runtime is described, not published.
- Absolute paths of our lab PC remain in some scripts and notes.
- Raw board logs from the measurement runs are not published (they contain network identifiers); the per-run CSVs and the two journal excerpts around the crash loop are. The own-model upload series (n=10, 3 October), the JTAG baseline and the notebook scores exist only as dated notes (`2-remote-lab/07-evidence/data/MEASURE_VI.md`), not as per-run logs.
