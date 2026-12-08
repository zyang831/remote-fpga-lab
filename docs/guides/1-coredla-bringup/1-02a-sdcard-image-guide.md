# Build and flash the SD card image

This guide builds the bootable SD card image for the DE25-Nano with CoreDLA support, from the BSP sources to a flashed card. It is REPLICATION step 2.

**What you get:** a 5500 MiB image with two partitions: FAT32 500M (boot) and ext3 5000M (rootfs, about 35% full). It holds the boot chain, the Ubuntu 22.04 rootfs, the corrected DLA device tree, the mSGDMA kernel modules, the UIO fix and the `app/` runtime payload.

**Time:** most of a day. The kernel and rootfs builds are the slow parts. The `app/` payload comes from [1-03a-runtime-build](1-03a-runtime-build.md), so build that first or in parallel.

**The approach:** Terasic's validated boot chain (ATF, U-Boot, kernel, rootfs), plus Altera's CoreDLA device-tree patch with a correction for this board. The SD image does not use Yocto. Yocto is used only for the cross-compile SDK ([1-03b-yocto-sdk-build](1-03b-yocto-sdk-build.md)).

All steps use this workspace:

```bash
TOP=/home/<user>/coredla_work/de25_nano_bringup
```

## How this guide relates to 1-02b and 1-02c

We first built a baseline image ([1-02b-sdcard-bsp-build](1-02b-sdcard-bsp-build.md), steps 1 to 9 here). It booted but had no working DLA. We then changed it ([1-02c-sdcard-image-changes](1-02c-sdcard-image-changes.md)). This guide merges both into one sequence, in the order you run it. You do not need the other two.

| our file | built | state |
|---|---|---|
| `rootfs_build/sdcard.img` | 2026-07-20 | Old baseline. Steps 1 to 9 only. Boots, but has wrong DLA addresses in the dtb, no msgdma modules, no UIO fix and no `app/`. |
| `matt/sdcard_v1.img` | 2026-07-29 | The image our board ran. Full sequence below. Its hash is in [NOT_INCLUDED.md](../../NOT_INCLUDED.md). |

## 0. Prerequisites

```bash
sudo apt install aarch64-linux-gnu-gcc aarch64-linux-gnu-g++ device-tree-compiler \
  u-boot-tools bison flex swig python3 openssl bc qemu-user-static \
  gawk chrpath liblz4-tool   # last three needed for the Yocto SDK (1-03b)
```

## 1. Clone Terasic repos (branch `de25_nano_revA_v1.0`)

```bash
mkdir -p $TOP && cd $TOP
git clone --depth 1 -b de25_nano_revA_v1.0 https://github.com/terasic/arm-trusted-firmware atf
git clone --depth 1 -b de25_nano_revA_v1.0 https://github.com/terasic/u-boot-socfpga u-boot
git clone --depth 1 -b de25_nano_revA_v1.0 https://github.com/terasic/linux-socfpga linux
```

`linux-socfpga` is ~2 GB — don't let a short timeout kill the clone.

## 2. Build ARM Trusted Firmware (bl31.bin)

```bash
cd $TOP/atf
export CROSS_COMPILE=aarch64-linux-gnu-
make -j$(nproc) PLAT=agilex5 bl31
# output: build/agilex5/release/bl31.bin
```

## 3. Devicetree: apply the CoreDLA patch, then fix the addresses

The patch ships with the FPGA AI Suite toolkit and targets the **base**
Agilex5 SoC dtsi (shared across all Agilex5 boards), so it applies cleanly to
Terasic's fork:

```bash
cd $TOP/linux
git apply --check /opt/altera/fpga_ai_suite_2025.3.1/dla/hps/ed4/yocto/meta-altera-fpga-coredla/recipes-kernel/linux/files/coredla-agilex5-dts.patch
git apply       /opt/altera/fpga_ai_suite_2025.3.1/dla/hps/ed4/yocto/meta-altera-fpga-coredla/recipes-kernel/linux/files/coredla-agilex5-dts.patch
```

### 3a. The addresses in that patch are wrong for this board

Confirmed 2026-07-21, not hypothetical. Root-caused via Platform Designer's
exported address map (`qsys_topaddress_map.amap`/`.csv`, Export → Address Map).

This board has an existing `subsys_periph.pb_cpu_0_s0` peripheral (Terasic's
Nios V temp/power/fan monitor subsystem, predates the DLA IP integration)
occupying `0x0`–`0x1ffff` of the `subsys_hps.lwhps2fpga` window. That pushes
the entire DLA address block up by `0xc000` relative to the generic patch's
assumptions. `lwhps2fpga`'s HPS-side physical base on this board is
`0x20000000`.

Correct **all five** nodes in
`$TOP/linux/arch/arm64/boot/dts/intel/socfpga_agilex5.dtsi`:

| Node | Stock patch | This board |
|---|---|---|
| `msgdma` (DMA0) | `0x20000000` | `0x2000c000` |
| `msgdma` (DMA1) | `0x20001000` | `0x2000d000` |
| `layout_transform0` | `0x20002000` | `0x2000e000` |
| `stream_controller0` | `0x20010000` | `0x2001c000` |
| `coredla0` | `0x20014000`, size `0x400` | `0x20020000`, size `0x800` |

`coredla0` also gets the size corrected — `0x800` matches the IP's declared
11-bit `C_CSR_AXI_ADDR_WIDTH`. Both the node name and its `reg` need
changing:

```
coredla0@20020000 {
        status = "okay";
        compatible = "generic-uio";
        interrupts = <0 49 4>;
        reg = <0x20020000 0x00000800>;
};
```

**Symptom if not fixed:** boot succeeds, `/dev/uio0` binds fine (UIO doesn't
check what's actually at the address), but every CSR access lands in
`subsys_periph.pb_cpu_0`'s space instead — silent, plausible-looking garbage,
no bus fault. Surfaces downstream as
`CoreDlaDevice::CoreDlaDevice: Assertion 'numInstances_ >= 1' failed` in
`dla_benchmark`/`streaming_inference_app`, and is easy to misdiagnose as a
Platform Designer/qsys hardware bug (an earlier pass at this genuinely did —
see `2-04-board-inference-services.md`). It is not; it is purely a stale devicetree
address.

**Don't copy these values blindly** if your qsys layout differs — re-derive
them the same way (Platform Designer → Export Address Map → find each DLA
component's offset within `lwhps2fpga`, add the bridge's HPS-side physical
base).

Fixing this later needs only `make dtbs` (seconds) plus a redeploy of the
`.dtb` — no kernel, U-Boot or bitstream rebuild.

## 4. Build the kernel

```bash
cd $TOP/linux
export ARCH=arm64
export CROSS_COMPILE=aarch64-linux-gnu-
make defconfig          # this fork's defconfig already has
                        # CONFIG_ARCH_INTEL_SOCFPGA=y, CONFIG_FPGA_MGR_STRATIX10_SOC=m,
                        # CONFIG_FPGA_BRIDGE=m, CONFIG_UIO=m, CONFIG_UIO_PDRV_GENIRQ=m
make -j$(nproc) Image dtbs modules
# outputs: arch/arm64/boot/Image
#          arch/arm64/boot/dts/intel/socfpga_agilex5_de25_nano.dtb
```

**Pitfall — never `sudo` a kernel build step.** `sudo` drops
`ARCH`/`CROSS_COMPILE` unless you use `sudo -E`, silently falling back to
host x86_64 and corrupting `modpost` (undefined x86-only symbols like
`page_offset_base`). It also leaves root-owned files that break later
non-root builds (`Error during sync of the configuration`). Recovery:
`sudo chown -R $USER:$USER .`, then rebuild. `sudo` is only for
`modules_install` (§9), which writes into a root-owned rootfs tree.

## 5. Build U-Boot

```bash
cd $TOP/u-boot
export ARCH=arm64
export CROSS_COMPILE=aarch64-linux-gnu-
make mrproper
make socfpga_agilex5_de25_nano_defconfig
ln -sf ../atf/build/agilex5/release/bl31.bin bl31.bin
make -j$(nproc)
# outputs: u-boot.itb, spl/u-boot-spl-dtb.hex
```

No manual handoff-blob injection: Terasic's board defconfig already bakes in
pinmux/clock/SDRAM for the stock DE25 Nano HPS subsystem. Only relevant if
your Platform Designer `hps_subsys.qsys` diverges from Terasic's stock HPS
config — this project's doesn't, it only added DLA IP on the fabric side.

## 6. Build the rootfs (Ubuntu 22.04 base + qemu-chroot)

```bash
mkdir -p $TOP/rootfs_build && cd $TOP/rootfs_build
wget -c https://cdimage.ubuntu.com/ubuntu-base/releases/22.04.3/release/ubuntu-base-22.04.3-base-arm64.tar.gz
mkdir -p rootfs
sudo tar -xzf ubuntu-base-22.04.3-base-arm64.tar.gz -C rootfs
sudo cp /usr/bin/qemu-aarch64-static rootfs/usr/bin/

# bind-mount for chroot
sudo mount -t proc /proc rootfs/proc
sudo mount -t sysfs /sys rootfs/sys
sudo mount -o bind /dev rootfs/dev
sudo mount -o bind /dev/pts rootfs/dev/pts
sudo cp /etc/resolv.conf rootfs/etc/resolv.conf

sudo chroot rootfs /bin/bash -c "export DEBIAN_FRONTEND=noninteractive; apt update && apt install apt-utils dialog --yes"
sudo chroot rootfs /bin/bash -c "export DEBIAN_FRONTEND=noninteractive; apt install language-pack-en-base sudo ssh net-tools ethtool iputils-ping rsyslog bash-completion vim-tiny kmod --yes"

# user + hostname
sudo chroot rootfs /bin/bash -c "
useradd terasic -m -s /bin/bash
echo terasic:<BOARD_PASSWORD> | chpasswd
addgroup terasic adm
addgroup terasic sudo
echo '127.0.0.1    localhost' >> /etc/hosts
echo 'de25-nano' > /etc/hostname
"

# network
sudo chroot rootfs /bin/bash -c "export DEBIAN_FRONTEND=noninteractive; apt install isc-dhcp-client network-manager --yes"
sudo mkdir -p rootfs/etc/NetworkManager/conf.d
printf '[keyfile]\nunmanaged-devices=*,except:type:wifi,except:type:gsm,except:type:cdma,except:type:ethernet\n' | sudo tee rootfs/etc/NetworkManager/conf.d/allow-ethernet.conf

# if apt gets interrupted mid-run, finish postinst before continuing:
sudo chroot rootfs /bin/bash -c "export DEBIAN_FRONTEND=noninteractive; dpkg --configure -a"

# unmount
sudo umount rootfs/dev/pts rootfs/dev rootfs/sys rootfs/proc
```

User `terasic` is UID 1000 — every later `chown` into the staging tree uses
`1000:1000`, not the host user.

## 7. Build the boot script

```bash
cd $TOP && rm -rf uboot-script && mkdir uboot-script && cd uboot-script
wget https://releases.rocketboards.org/2023.12/qspi/agilex5/agilex5_uboot.txt -O uboot.txt
```

Edit the `mmc0` branch of `uboot.txt` to:

```
if test ${target} = "mmc0"; then
	bridge enable;
	echo "Found kernel in mmc0";
	mmc rescan;
	fatload mmc 0:1 ${kernel_addr_r} Image;
	fatload mmc 0:1 ${fdt_addr_r} socfpga_agilex5_de25_nano.dtb;
	setenv bootargs "console=ttyS0,115200 root=${mmcroot} rw rootwait";
	booti ${kernel_addr_r} - ${fdt_addr_r};
	exit;
fi
```

(`mmcroot`, `kernel_addr_r`, `fdt_addr_r` are env defaults from
`include/configs/socfpga_soc64_common.h` — no need to set them.)

`bridge enable` opens the LWH2F bridges but does **not** configure the FPGA
fabric — see §13.

The vendor doc's `uboot_script.its` URL 404s (rocketboards reorganized
releases). Use the plain script wrapper, same result:

```bash
mkimage -A arm64 -O linux -T script -C none -a 0 -e 0 -n "DE25 Nano boot script" -d uboot.txt boot.scr.uimg
```

## 8. Stage the FAT (boot) partition

```bash
cd $TOP/rootfs_build && mkdir -p fatfs
cp $TOP/u-boot/u-boot.itb fatfs/
cp $TOP/linux/arch/arm64/boot/Image fatfs/
cp $TOP/linux/arch/arm64/boot/dts/intel/socfpga_agilex5_de25_nano.dtb fatfs/
cp $TOP/uboot-script/boot.scr.uimg fatfs/
```

**This copy is the step that got missed the first time.** The dtsi source had
the corrected addresses from §3a, but the built `.dtb` was never re-copied
into `fatfs/`, so the first image shipped the stale one. After any dtsi
change: `make dtbs`, re-copy, re-bake. Verify what you staged:

```bash
dtc -I dtb -O dts fatfs/socfpga_agilex5_de25_nano.dtb 2>/dev/null \
  | grep -E 'coredla0@|msgdma@200|stream_controller0@|layout_transform0@'
# expect: msgdma@2000c000, msgdma@2000d000, layout_transform0@2000e000,
#         stream_controller0@2001c000, coredla0@20020000
```

## 9. Stage the ext3 (rootfs) partition

### 9a. Kernel modules

```bash
cd $TOP/linux
export ARCH=arm64
export CROSS_COMPILE=aarch64-linux-gnu-
sudo make -j$(nproc) modules_install INSTALL_MOD_PATH=$TOP/rootfs_build/rootfs
```

### 9b. msgdma modules (not covered by `modules_install`)

`altera-msgdma.ko` isn't in the default module set, and `msgdma_userio.ko` is
this project's own out-of-tree driver — copy both in by hand and re-run
`depmod`:

```bash
KVER=6.12.11-gd7d192a9ddd9-dirty
MODDIR=$TOP/rootfs_build/rootfs/lib/modules/$KVER/kernel/drivers/dma
sudo cp $TOP/linux/drivers/dma/altera-msgdma.ko    $MODDIR/
sudo cp $TOP/msgdma_userio_module/msgdma_userio.ko $MODDIR/
sudo depmod -b $TOP/rootfs_build/rootfs $KVER
```

Load order matters: `altera-msgdma.ko` before `msgdma_userio.ko`.

### 9c. UIO bind fix

```bash
echo 'options uio_pdrv_genirq of_id=generic-uio' \
  | sudo tee $TOP/rootfs_build/rootfs/etc/modprobe.d/coredla-uio.conf
```

Without it `uio_pdrv_genirq` never binds the `compatible = "generic-uio"` DLA
nodes and the runtime dies at `Failed to open - /dev/uio0`.

### 9d. `app/` runtime payload (~513 MB)

Built by `1-03a-runtime-build.md` (§§5–7); staged into
`rootfs_build/rootfs/home/terasic/app`, which is what lands in the image:

- `dla_benchmark`, `streaming_inference_app`, `image_streaming_app`
- `libcoreDlaRuntimePlugin.so`, `libcoreDLAHeteroPlugin.so`,
  `libhps_platform_mmd.so`, `libdla_compiled_result.so`,
  `libformat_reader.so`, OpenVINO 2024.6 + OpenCV 4.8 libs, `plugins.xml`
- `sdklibs/` — the Yocto SDK's own loader + glibc 2.38 libs, because the
  board rootfs is Ubuntu 22.04 (glibc 2.35) while the cross-built binaries
  need `GLIBC_2.38`/`GLIBCXX_3.4.32`. `LD_LIBRARY_PATH` cannot fix this: the
  ELF interpreter path is baked in at link time and the kernel invokes that
  loader before libc is resolved. Every binary runs as
  `./sdklibs/ld-linux-aarch64.so.1 --library-path ./sdklibs:. ./dla_benchmark`
  — hence the patched `run_inference_stream.sh`, `run_image_stream.sh` and
  the `dla_benchmark.sh` wrapper.
- `resnet-50-tf/` — compiled models `resnet50_nosoftmax.bin`,
  `resnet50_softmax.bin` (147 MB each), `AGX5_Small_*.arch`, sample images

Everything under `app/` must end up `1000:1000` (`sudo chown -R 1000:1000`),
otherwise it's root-owned on the board and `terasic` can't run it.

## 10. Patch the image assembly script

```bash
cd $TOP/rootfs_build
wget https://releases.rocketboards.org/release/2020.11/gsrd/tools/make_sdimage_p3.py
```

This 2020-era script passes `-F 32` to `mkfs.vfat` as a single argv token,
which dosfstools 4.2+ rejects with `Bad FAT type : 32`. Fix line ~455:

```python
params = ["-F","32","-I"]   # was: ["-F 32","-I"]
```

## 11. Assemble the image

```bash
cd $TOP/rootfs_build
IMG=$TOP/images/sdcard_v1.img   # steps 12 and 13 use $IMG too
mkdir -p $TOP/images
sudo python3 make_sdimage_p3.py -f \
  -P fatfs/*,num=1,format=fat32,size=500M \
  -P rootfs/*,num=2,format=ext3,size=5000M \
  -s 5500M \
  -n $IMG
```

Do not write to `rootfs_build/sdcard.img`: that name is the old 2026-07-20 baseline. When you rebuild, raise the version number (`sdcard_v2.img`) rather than overwrite an image that you know works.

## 12. Verify before flashing

```bash
sudo losetup -Pf $IMG; LOOP=$(sudo losetup -j $IMG | cut -d: -f1)

sudo mount -o ro ${LOOP}p1 /mnt
ls /mnt                                   # Image, u-boot.itb, boot.scr.uimg, .dtb
dtc -I dtb -O dts /mnt/socfpga_agilex5_de25_nano.dtb 2>/dev/null \
  | grep -E 'coredla0@|msgdma@200'        # expect the §8 addresses
sudo umount /mnt

sudo mount -o ro ${LOOP}p2 /mnt
cat /mnt/etc/modprobe.d/coredla-uio.conf
ls /mnt/lib/modules/*/kernel/drivers/dma/ | grep -i msgdma
ls /mnt/home/terasic/app | head
sudo umount /mnt

sudo losetup -d $LOOP
```

## 13. Flash

Destructive. Identify the SD card device with `lsblk` before and after
inserting the card — writing to the wrong `/dev/sdX` destroys that disk.

```bash
lsblk
sudo dd if=$IMG of=/dev/sdX bs=4M status=progress conv=fsync
sync
```

---

## What the image does not contain

These come later, after the first boot.

**FPGA configuration.** The image has no `.rbf` in `/lib/firmware` and no bitstream in the FAT partition. The boot script's `bridge enable` opens the bridges, but nothing configures the fabric. On a cold boot, any MMIO to `0x2000_0000+` therefore aborts. If `altera-msgdma` loads automatically in that state, it reads its CSR from the IRQ handler during probe: `msgdma_irq_handler` → synchronous external abort → kernel panic.

`2-remote-lab/04-board-services/board_setup.sh` fixes this ([2-04-board-inference-services](../2-remote-lab/2-04-board-inference-services.md)). It installs `coredla-fpga-up.sh` and `coredla-fpga.service`. They program the fabric through the fpga_manager overlay, wait for `state == operating`, and only then load the modules. It also installs the overlay under the name that `coredla-fpga-up.sh` expects, `my_overlay.dtb`.

**Wi-Fi driver** for the AIC8800D80 dongle: no `aic8800` module in `/lib/modules`. See [2-04b-board-network-wifi](../2-remote-lab/2-04b-board-network-wifi.md).

**Mender and Tailscale.** See [2-05-mender-ota-tailscale](../2-remote-lab/2-05-mender-ota-tailscale.md).

## Keep the staging tree in step with the board

Work done directly on the live board over ssh never comes back to
`rootfs_build/rootfs`. Reflashing reverts anything applied only on-target —
`app/` updates, patched scripts, network config. Restage into the tree first,
or capture what the board has before you flash.
