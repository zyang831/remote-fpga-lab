# 02-sdcard-image: SD image sources

Sources that [1-02a-sdcard-image-guide](../../docs/guides/1-coredla-bringup/1-02a-sdcard-image-guide.md) uses to build the board's SD image.

| folder | contents |
|---|---|
| `patches/socfpga_agilex5.dtsi.patch` | adds the CoreDLA nodes to the kernel device tree |
| `patches/dwc2-host-fifo.patch` | USB host FIFO fix for the USB webcam |
| `patches/aic8800d80-de25nano.patch` | driver fixes for the USB Wi-Fi dongle, used by [2-04b-board-network-wifi](../../docs/guides/2-remote-lab/2-04b-board-network-wifi.md) |
| `kernel-module/` | the mSGDMA user-IO kernel module (`msgdma_userio`) |
| `boot/` | U-Boot scripts (`uboot.txt`, `boot_coredla.txt`) |
| `fpga_reload/fpga_full.dts` | device-tree overlay source for a full FPGA reload |
| `scripts/` | install scripts for the prebuilt-bundle path, run in order `01_` to `05_`. `stage_app_from_board.sh` copies the `~/app` runtime off a working board. |

The prebuilt bundle that `scripts/` installs is not published (see [NOT_INCLUDED.md](../../docs/NOT_INCLUDED.md)). Its notes are in [`docs/archive/COREDLA_RELEASE_README.md`](../../docs/archive/COREDLA_RELEASE_README.md).
