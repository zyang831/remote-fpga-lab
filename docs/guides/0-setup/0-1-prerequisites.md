# Prerequisites

Read this first. It lists what you must have before the setup starts. The setup uses one PC, the lab PC, for everything: the Quartus and Yocto builds, the SD image, the Mender server, the lab backend and the serial link to the board.

**Setup path:**

1. **This page.** Prerequisites.
2. [0-2-lab-pc-tools](0-2-lab-pc-tools.md). Install Quartus, the AI Suite and the build tools. Clone the repository and set `lab.env`.
3. [0-3-mender-server-backend](0-3-mender-server-backend.md). Start the Mender server, the lab backend and the OTA scripts.
4. [0-4-board](0-4-board.md), section A. Connect the board and check the serial console. Sections B (Wi-Fi and SSH) and C (Tailscale) come later, in the end-to-end setup, because they need the kernel built there.
5. [End-to-end setup](../../REPLICATION.md). The CoreDLA bring-up is steps 1 to 3 and checks 1 and 2. Steps 4 to 6 add the models and remote updates.

## The lab PC

| item | needed |
|---|---|
| operating system | Ubuntu 24.04 |
| RAM | 32 GB or more (the Mender stack alone needs 16 GiB; our PC had 62 GB) |
| free disk | 200 GB or more |
| licensed tools | Quartus Prime Pro and the AI Suite (see below) |
| ports | a USB port for the board's UART cable, an SD card reader |

The RAM and disk figures are our sizing, not vendor figures. Check your PC:

```bash
./preflight.sh --part1
```

## Accounts and licences

| item | where from |
|---|---|
| Quartus Prime Pro 25.3.1 with licence | Altera |
| Altera FPGA AI Suite 2025.3.1 with licence (includes OpenVINO 2024.6 and the Yocto recipe) | Altera |
| Terasic DE25-Nano resource package and GHRD | Terasic |
| Tailscale account (free plan is enough) | tailscale.com |
| Wi-Fi network the dongle can join | you |

Mender and Docker images need no account.

## Network

We connect the lab PC and the board through Tailscale, a private network that works across routers and campus Wi-Fi. Every machine reaches the board by the name `coredla`, and the board reaches the Mender server by the lab PC's Tailscale name. Tailscale is recommended, not required: a shared LAN also works. We tested the setup only with Tailscale.

## Hardware

- Terasic DE25-Nano board and its power supply.
- microSD card, 32 GB or larger.
- USB-UART cable (the board's UART port to the lab PC). This is your first link to the board.
- USB-Blaster or the on-board JTAG, if you program the fabric by JTAG.
- USB Wi-Fi dongle, chipset AIC8800D80. This is the verified network path.
- For Part 2 only: a USB or MIPI camera.

## Decide these before you start

| decision | default | where it is used |
|---|---|---|
| Board account password | set your own, use SSH keys | 0-4, `BOARD_PASSWORD` |
| Wi-Fi SSID and password | none | 0-4, `WIFI_PASSWORD` |
| Mender admin email and password | none | 0-3 |
| Tailscale name of the board | `coredla` | 0-4, 2-05 |
| Repository location and `lab.env` paths | `lab.env` defaults | all |

Secrets stay in your shell and in `lab-backend.env`. None goes in the repository.

## Check

You are ready for 0-2 when the RAM and disk lines of `./preflight.sh --part1` pass and you have the licences and the hardware above. The tool lines can still fail: 0-2 installs those tools.
