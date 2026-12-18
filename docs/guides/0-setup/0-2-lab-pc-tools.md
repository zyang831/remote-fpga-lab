# Set up the lab PC tools

This is step 2 of the [setup path](0-1-prerequisites.md). It installs the vendor tools and the build tools on the lab PC, clones the repository and sets `lab.env`. After it, the PC is ready for the Mender server ([0-3](0-3-mender-server-backend.md)) and for the builds in [REPLICATION.md](../../REPLICATION.md).

**Time (our estimate):** two to three hours to install and check the tools. The builds themselves are the end-to-end setup.

## What you need

- The lab PC from [0-1](0-1-prerequisites.md): Ubuntu 24.04, 32 GB RAM or more, 200 GB free disk or more.
- An internet connection. The Linux kernel sources alone are about 2 GB.
- Root access for the package installs and for the Yocto and SD-image steps. The builds ask before they need it.

## Step 1. Install Quartus and the AI Suite

Install them yourself, with your licences:

- Quartus Prime Pro 25.3.1.
- Altera FPGA AI Suite 2025.3.1, at `/opt/altera/fpga_ai_suite_2025.3.1`. It brings the OpenVINO 2024.6 runtime.
- Download the Terasic DE25-Nano resource package and GHRD.

Add the Quartus `bin` folder to `PATH` in your shell profile, for example `export PATH=$HOME/altera_pro/25.3.1/quartus/bin:$PATH`. Use the folder of your install.

**Check:** `quartus_sh --version` shows 25.3.1.

## Step 2. Install the build tools

Install the packages that [1-03a](../1-coredla-bringup/1-03a-sdcard-image-guide.md) section 0 lists: the aarch64 cross compiler, `device-tree-compiler`, `u-boot-tools`, `bison`, `flex`, `swig`, `bc`, `qemu-user-static`, and the Yocto host tools (`gawk`, `chrpath`, `liblz4-tool`). Do not upgrade the system `cmake`: [1-02b](../1-coredla-bringup/1-02b-runtime-build.md) pins its own version in a venv.

The guides name more packages at the step that needs them.

**Check:** `aarch64-linux-gnu-gcc --version`, `dtc --version` and `mkimage -V` all print a version.

## Step 3. Install the server and OTA tools

- Docker Engine and the Compose plugin. [2-05](../2-remote-lab/2-05-mender-ota-tailscale.md) section 1.1 gives the apt commands.
- The Tailscale client. 2-05 section 1.2 gives the commands. Sign the lab PC in to your tailnet with `sudo tailscale up`. The board joins the same tailnet in [0-4](0-4-board.md) section C. Tailscale is recommended, not required, but it is the network we tested with.
- Python 3.12. If your distribution lacks it, `uv venv --python 3.12` installs one.
- `mender-artifact`, on `PATH`. Get it from the Mender downloads page. The OTA scripts call it to package artifacts.
- Git, `curl`, `ssh`, `sshpass`, `rsync`, `scons`, and a serial terminal such as `picocom`.
- `python3-requests` and `python3-pil` for the system `python3`: the evidence scripts in `2-remote-lab/07-evidence/` use them (`sudo apt-get install -y python3-requests python3-pil`).
- Add your user to the `dialout` group so you can open the serial port: `sudo usermod -aG dialout $USER`, then log in again.

**Check:** `docker compose version`, `python3.12 --version` and `mender-artifact --version` all print a version. `tailscale status` lists the lab PC.

## Step 4. Get the repository and set `lab.env`

Clone the repository. Open [`lab.env`](../../../lab.env) and set each path to match this PC. Set `AI_SUITE_ROOT` and `OPENVINO_ROOT` if your install paths differ from the defaults. A value already in your shell wins over the file.

Create the work folder the guides use:

```bash
mkdir -p ~/coredla_work/de25_nano_bringup
```

**Check:**

```bash
bash -c '. ./lab.env; echo $BOARD_SSH $BACKEND_URL $AI_SUITE_ROOT'
./preflight.sh --part1
```

The first command prints the three values. `preflight.sh` shows no `FAIL` line. `TODO` lines are files that the builds create later.

## What this PC builds later

The end-to-end setup ([REPLICATION.md](../../REPLICATION.md)) gives the order. Start the Yocto SDK build (step 2) first and let it run while Quartus compiles step 1.

| REPLICATION step | guide | output |
|---|---|---|
| 1 Fabric design | [1-01](../1-coredla-bringup/1-01-fabric-coredla-runbook.md) | `*.core.rbf`, `.dtbo` |
| 2 Runtime and inference server (start the SDK build first, alongside step 1) | [1-02a](../1-coredla-bringup/1-02a-yocto-sdk-build.md), [1-02b](../1-coredla-bringup/1-02b-runtime-build.md), `2-remote-lab/01-dla-server/build.sh` | SDK, runtime libraries, `dla-server` |
| 3 SD image | [1-03a](../1-coredla-bringup/1-03a-sdcard-image-guide.md) | `sdcard.img`, written to the card |
| 3b Board network | [0-4-board](0-4-board.md) section B | `aicpkg.tgz`, Wi-Fi and SSH on the board |
| 4 Models | `2-remote-lab/03-training/compile.sh <name>` | `graph.bin` per model |
| 5 Board services | [04-board-services/README.md](../../../2-remote-lab/04-board-services/README.md) | `.dtbo`, `boot.scr.uimg` |

Put each output at the path that [NOT_INCLUDED.md](../../NOT_INCLUDED.md) and `lab.env` give. The OTA scripts look for the files there.

## Common problems

| symptom | cause | fix |
|---|---|---|
| `quartus_sh: command not found` | Quartus `bin` folder not on `PATH` | step 1 |
| `bb.fatal: required tools (HOSTTOOLS)` | missing host tools | step 2 |
| bitbake fails on user namespaces | AppArmor restriction on an Ubuntu 24.04 host | build in the 1-02a container, or 1-02a "Host builds only" |
| builds run out of memory | under 32 GB RAM | add swap, or use a bigger PC |
| `permission denied` on `/dev/ttyUSB0` | user not in `dialout`, or not logged in again | step 3 |
