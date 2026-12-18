# Set up the lab with an AI agent

This page lets an AI coding agent (for example Claude Code) replicate the lab for you. The agent follows [REPLICATION.md](REPLICATION.md) step by step and stops at the points that need you. It adds no setup steps of its own. If the two pages disagree, REPLICATION.md wins.

## For you (the user)

An agent cannot do everything. You must do these yourself:

- Install Quartus Prime Pro 25.3.1 and the Altera FPGA AI Suite 2025.3.1, with valid licences.
- Download the Terasic DE25-Nano resource package and GHRD.
- Connect the board: power, USB-UART, USB-Blaster (JTAG), network. Insert the microSD card.
- Sign in to Tailscale (`tailscale up`) and create the Mender admin account.

Before you start the agent:

1. Run `./preflight.sh` in the repository root. Fix every `FAIL`. Add `--part1` to skip the Part 2 items.
2. Export `BOARD_SUDO` in the shell that starts the agent, if you want it to run the sudo-gated measurement scripts. Never write it to a file.
3. Set the Claude Code permissions so the agent can run `ssh`, `scp`, `git`, `docker`, `python`, `pip`, `quartus_*` and the repository scripts without asking. Keep SD-card writes, `sudo` and live deployments on "ask". If Claude Code runs commands in a sandbox, the sandbox may not resolve Tailscale names (`coredla`, the Mender host): allow `ssh` and `scp` to run outside it, or add the tailnet hosts to its network allowlist.
4. Give the agent this prompt:

   > Read `docs/AGENT_SETUP.md` and follow it. Set up the project as `docs/REPLICATION.md` describes. Ask me at every gate.

Expect Part 1 to take several days. Most of the time is unattended builds. Part 2 takes about a day.

## Setup order

The agent follows the same path as a person. Each guide ends with a check. Do not start the next guide until the check passes.

1. [0-1-prerequisites](guides/0-setup/0-1-prerequisites.md). Run `./preflight.sh --part1`. Check the lab PC has the RAM and disk.
2. [0-2-lab-pc-tools](guides/0-setup/0-2-lab-pc-tools.md). Vendor tools, build tools, server tools, repository and `lab.env`. When its check passes, start REPLICATION step 1 (Quartus) and step 2.1 (Yocto SDK) in the background. Do items 3 and 4 and step 4.1 (model compiles) while they run.
3. [0-3-mender-server-backend](guides/0-setup/0-3-mender-server-backend.md). Mender server, backend, OTA scripts.
4. [0-4-board](guides/0-setup/0-4-board.md) section A. Connect the board and check the console. Sections B and C wait for step 3b.
5. [REPLICATION.md](REPLICATION.md). First the CoreDLA bring-up: steps 1 to 3, step 3b, checks 1 and 2. Then the models and remote updates: steps 4 to 6, checks 3 to 6. Then Part 2 if the user wants it.

## Rules for the agent

1. Run `./preflight.sh` first.
   - `FAIL`: stop and report the item and its fix hint. Do not continue.
   - `MANUAL`: ask the user to confirm the item. Do not assume it.
   - `TODO`: the setup builds this file itself. Continue.
2. Follow [REPLICATION.md](REPLICATION.md) in order. Open a guide only when a step names it. Read `lab.env` and use its paths. Do not hard-code paths.
3. Ask the user before each **gate**:
   - writing to the SD card or any block device (`dd`, `bmaptool`)
   - programming the FPGA over JTAG
   - any `sudo` command, on the lab PC or on the board
   - creating a Mender or Tailscale account, token or auth key
   - `deploy.sh`, `build-model.sh` deployment or any Mender deployment to a live board
   - `tc` traffic shaping (`run_D8.py stall`)
4. Never print, log or commit a secret. Secrets live only in `2-remote-lab/06-backend/lab-backend.env` (mode 600) and in shell variables.
5. Append every step to a local `setup-log.md` (do not commit it): the command, the result, and any deviation from the guide.
6. If a step fails, retry once using the guide's own troubleshooting text. If it still fails, stop and use the report template below. Do not change hardware settings or skip a check to move on.
7. Never edit published guides to hide a problem. Report it instead.

## Steps

`gate` means ask first. `human` means the user must do it. The pass check for each step is in [REPLICATION.md](REPLICATION.md).

| # | REPLICATION step | agent does | gate | human |
|---|---|---|---|---|
| 0 | Set up `lab.env` | Check each path. Export overrides in the shell. | | |
| 1 | Fabric design | Run the Quartus flow in 1-01 Phase 1. Collect `*.core.rbf` and `.dtbo`. | | Install Quartus and the licence. Download the GHRD. |
| 2 | Runtime and inference server | Start the SDK build (1-02a) at the same time as step 1, then, the runtime (1-02b), then `2-remote-lab/01-dla-server/build.sh`. Apply the MMD change of 1-01 Phase 3 step 9 ("Patch four files") before 1-02b. | Copy files to the board. | |
| 3 | SD image | Build the image with 1-03a (needs `app/` from step 2). | Write the SD card. | Insert the card. Watch the serial console. |
| 3b | Board network | Run `board_bootstrap.py` ([0-4-board](guides/0-setup/0-4-board.md) section B) after the SD card is flashed. Then join the board to Tailscale (section C) and export `BOARD_SSH=terasic@coredla`. | `sudo` on the board. Create the Tailscale auth key. | Plug in the UART cable and the dongle. Remove an old `coredla` node in the Tailscale console. |
| 4 | Models | `03-training/compile.sh <name>` while lanes A and B build. `05-ota-artifacts/build-model.sh <name>` after step 1. | | |
| 5 | Board services | Follow `04-board-services/README.md`, then `board_setup.sh` on the board. | `sudo` on the board. | |
| 6 | Mender | Accept the device (2-05 section 2.5), set `DEVICE_ID`, restart the backend, run 2-05 Part 3. First deployments with `deploy.sh`. | Deploy. | Accept the device in the Mender web UI. |
| 7 | Lab backend (Part 2) | Create the venv, install requirements, fill `lab-backend.env`, run `test_main.py`, install the service. | Install the systemd unit (`sudo`). | |
| M | Measurements (optional) | Run the scripts in REPLICATION.md, "Reproduce the measurements". | `sudo`, `tc`. | |

## Done

The setup is done when:

- the six [Part 1 checks](REPLICATION.md#part-1-checks) pass, and
- for Part 2, both checks under step 7 pass.

Report each check as pass or fail with the number that proves it (for example "top-1 agreement 109/110"). A different file hash is not a failure.

## Report template

When you stop, tell the user:

- **Step:** the REPLICATION step and guide section.
- **Command:** the exact command that failed.
- **Error:** the last error line.
- **Tried:** what you tried.
- **Need:** what you need from the user.
