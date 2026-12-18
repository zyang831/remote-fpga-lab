# 04-board-services: what runs on the board

systemd units, scripts, Mender update modules and device-tree sources for the board. `board_setup.sh` installs them in one run. This is REPLICATION step 5.

## Files

| file | installed to | what it does |
|---|---|---|
| `board_setup.sh` | run once, as root on the board | installs the Mender client and the files below, except `dla-server.*`. Safe to run again. Reboot afterwards. |
| `mender.conf` | `/etc/mender/` | Mender client settings. Set your server URL first. |
| `coredla-model` | `/usr/share/mender/modules/v3/` | update module for a classifier (bitstream, overlay, graph, labels) |
| `coredla-runtime` | `/usr/share/mender/modules/v3/` | update module for the inference stack in `/opt/dla` |
| `fpga-reconfig` | `/usr/share/mender/modules/v3/` | update module for a student bitstream. Reprograms live, no reboot. |
| `coredla-fpga-up.sh`, `coredla-fpga.service` | `/usr/local/sbin/`, systemd | programs the FPGA from `/lib/firmware` and loads the fabric drivers |
| `dla-server.sh`, `dla-server.service` | through the `coredla-runtime` artifact (`05-ota-artifacts/build-runtime.sh`) | starts the inference server |
| `dla-watchdog.sh`, `.service`, `.timer` | `/usr/local/sbin/`, systemd | restarts `dla-server` when its live picture stalls. Checks every 30 s. |
| `fpga-stuck-detector.sh`, `.service` | `/usr/local/sbin/`, systemd | panics the board when an FPGA reprogram wedges, so that it resets |
| `90-coredla.rules` | `/etc/udev/rules.d/` | gives the `terasic` group access to the DLA's `/dev/uio*` and `/dev/msgdma_coredla*` |
| `90-ota-watchdog.conf` | `/etc/systemd/system.conf.d/` | systemd feeds the HPS hardware watchdog |
| `90-ota-panic.conf` | `/etc/sysctl.d/` | reboots 10 s after a kernel panic |
| `overlay_dla.dts`, `overlay_ghrd.dts` | compiled to `.dtbo` | device-tree overlays for the CoreDLA design and the GHRD design |
| `socfpga_agilex5_de25_nano.nodla.dts` | compiled to the FAT partition | base device tree without the DLA nodes. The overlay adds them. |
| `boot.txt` | compiled to `boot.scr.uimg` on the FAT partition | U-Boot boot script |
| `test_fpga_stuck_detector.sh` | not installed | test for `fpga-stuck-detector.sh` |
| `board_bootstrap.py`, `test_board_bootstrap.py` | not installed (runs on the lab PC) | gives a fresh board Wi-Fi and SSH over the serial cable, see [0-4-board](../../docs/guides/0-setup/0-4-board.md). The test uses a simulated board. |

## Before you run `board_setup.sh`

`board_setup.sh` also needs three compiled files next to it. Build them on the lab PC:

```bash
cd 2-remote-lab/04-board-services
dtc -@ -I dts -O dtb -o overlay_dla.dtbo overlay_dla.dts
dtc -@ -I dts -O dtb -o socfpga_agilex5_de25_nano.nodla.dtb socfpga_agilex5_de25_nano.nodla.dts
mkimage -A arm64 -O linux -T script -C none -a 0 -e 0 -n "DE25 Nano boot script" -d boot.txt boot.scr.uimg
```

Both `dtc` commands need `-@`. Without it the base device tree has no symbols, the overlay cannot resolve `&intc`, and `coredla-fpga` fails with `echo: I/O error` (dmesg: `OF: resolver: no symbols in root of device tree`).

Then copy the folder to the board (the board has no `rsync`) and run `board_setup.sh` as root. `MENDER_URL` sets your server in `/etc/mender/mender.conf`; without it the file keeps the placeholder:

```bash
tar cf - --exclude __pycache__ . | ssh terasic@coredla 'mkdir -p ~/board-services && tar xf - -C ~/board-services'
ssh -t terasic@coredla 'sudo env MENDER_URL=https://<host>.<tailnet>.ts.net ~/board-services/board_setup.sh && sudo reboot'
```

It mounts the FAT partition at `/mnt/fat` itself. After the reboot, `systemctl is-active coredla-fpga` prints `active` and `/dev/uio0` exists. The apt step prints `Could not execute systemctl` once; that is harmless.

The DLA bitstream itself is not in the repository. Put it at `$DLA_RBF` (see [NOT_INCLUDED.md](../../docs/NOT_INCLUDED.md)). On first install, `board_setup.sh` takes the boot bitstream from `/mnt/fat/golden_top.core.rbf`, which [1-01](../../docs/guides/1-coredla-bringup/1-01-fabric-coredla-runbook.md) Phase 3 step 14 puts there: do the bring-up first.
