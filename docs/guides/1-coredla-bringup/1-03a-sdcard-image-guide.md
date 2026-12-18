# Build and flash the SD card image

This guide builds the bootable SD card image for the DE25-Nano with CoreDLA support, from the BSP sources to a flashed card. It is REPLICATION step 3.

**What you get:** a 5500 MiB image with two partitions: FAT32 500M (boot) and ext3 5000M (rootfs, about 31% full). It holds the boot chain, the Ubuntu 22.04 rootfs, the DLA device tree, the mSGDMA kernel modules, the UIO fix and the `app/` runtime payload. It already contains the kernel, device-tree and module work of [1-01](1-01-fabric-coredla-runbook.md) Phase 3 steps 1-7, so you do not do those steps separately.

**Time:** most of a day. The kernel and rootfs builds are the slow parts. The `app/` payload comes from [1-02b-runtime-build](1-02b-runtime-build.md), so build that first. It needs the Yocto SDK ([1-02a](1-02a-yocto-sdk-build.md)), which you can start at the same time as the Quartus build.

**The approach:** Terasic's validated boot chain (ATF, U-Boot, kernel, rootfs), plus this repository's device-tree patch for the step 1 design. The SD image does not use Yocto. Yocto is used only for the cross-compile SDK ([1-02a-yocto-sdk-build](1-02a-yocto-sdk-build.md)).

All steps use these two paths. `TOP` here is the `de25_nano_bringup` folder; [1-02b](1-02b-runtime-build.md) uses `TOP` for its parent, `coredla_work`:

```bash
TOP=/home/<user>/coredla_work/de25_nano_bringup
REPO=/path/to/this/repository
```

The hash of the image our board ran is in [NOT_INCLUDED.md](../../NOT_INCLUDED.md).

## 0. Prerequisites

```bash
sudo apt install gcc-aarch64-linux-gnu g++-aarch64-linux-gnu device-tree-compiler \
  u-boot-tools bison flex swig python3 openssl bc qemu-user-static \
  gawk chrpath liblz4-tool   # last three needed for the Yocto SDK (1-02a)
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

## 3. Devicetree: apply the repository patch

Apply this repository's patch to the base Agilex 5 dtsi. It adds the nodes of the step 1 design: one mSGDMA, its user-IO device and the DLA CSR window.

```bash
cd $TOP/linux
git apply --check $REPO/1-coredla-bringup/02-sdcard-image/patches/socfpga_agilex5.dtsi.patch
git apply         $REPO/1-coredla-bringup/02-sdcard-image/patches/socfpga_agilex5.dtsi.patch
```

If `git apply` reports `corrupt patch` or `patch does not apply`, the file has CRLF line endings (a Windows checkout). The repository's `.gitattributes` keeps it LF on a fresh checkout.

Do not use the AI Suite's `coredla-agilex5-dts.patch`. It describes a different design (two mSGDMAs, a layout transform and a stream controller at other addresses), and its addresses collide with this board's `subsys_periph.pb_cpu_0_s0` (Terasic's Nios V monitor, `0x0`-`0x1ffff` of the `lwhps2fpga` window).

The nodes, with `lwhps2fpga` at HPS physical `0x20000000`:

| node | address | size | from the step 1 design |
|---|---|---|---|
| `coredla0@20020000` (`generic-uio`) | `0x20020000` | `0x800` | DLA CSR, 11-bit `C_CSR_AXI_ADDR_WIDTH` |
| `msgdma@20021000` (`altr,socfpga-msgdma`) | `0x20021000` CSR, `0x20021020` descriptor | `0x20` each | `coredla_msgdma` |
| `msgdma_coredla0` (`intel,msgdma-userio-1.0`) | DDR window `0xB0000000`-`0xBFFFFFFF` | | user-space handle on that mSGDMA |

**Symptom of a wrong address:** boot succeeds and `/dev/uio0` binds (UIO does not check what is at the address), but every CSR access lands in another component. `dla_benchmark` then fails with `CoreDlaDevice::CoreDlaDevice: Assertion 'numInstances_ >= 1' failed`. It is a device-tree address, not a hardware bug. If your Platform Designer layout differs, re-derive the addresses: Platform Designer, Export Address Map, each component's offset in `lwhps2fpga` plus `0x20000000`.

A device-tree fix needs only `make dtbs` and a new `.dtb` on the FAT partition: no kernel, U-Boot or bitstream rebuild.

## 4. Build the kernel

```bash
cd $TOP/linux
export ARCH=arm64
export CROSS_COMPILE=aarch64-linux-gnu-
make defconfig          # this fork's defconfig already has
                        # CONFIG_ARCH_INTEL_SOCFPGA=y, CONFIG_FPGA_MGR_STRATIX10_SOC=m,
                        # CONFIG_FPGA_BRIDGE=m, CONFIG_UIO=m
scripts/config --module CONFIG_ALTERA_MSGDMA --module CONFIG_UIO_PDRV_GENIRQ
make syncconfig
make -j$(nproc) Image dtbs modules
cat include/config/kernel.release   # 6.12.11-gd7d192a9ddd9-dirty (-dirty: the dtsi patch)
# outputs: arch/arm64/boot/Image
#          arch/arm64/boot/dts/intel/socfpga_agilex5_de25_nano.dtb  (md5 f432d939dcdab3e18cb4c8a8536ec828)
#          drivers/dma/altera-msgdma.ko
```

**Pitfall — never `sudo` a kernel build step.** `sudo` drops
`ARCH`/`CROSS_COMPILE` unless you use `sudo -E`, silently falling back to
host x86_64 and corrupting `modpost` (undefined x86-only symbols like
`page_offset_base`). It also leaves root-owned files that break later
non-root builds (`Error during sync of the configuration`). Recovery:
`sudo chown -R $USER:$USER .`, then rebuild. `sudo -E` is only for
`modules_install` (§9), which writes into a root-owned rootfs tree.

### 4a. The mSGDMA user-IO module

`msgdma_userio.ko` is this project's out-of-tree driver. Build it from the repository against this kernel. The Makefile's target is `all` (there is no `modules` target):

```bash
mkdir -p $TOP/msgdma_userio_module
cp $REPO/1-coredla-bringup/02-sdcard-image/kernel-module/* $TOP/msgdma_userio_module/
cd $TOP/msgdma_userio_module
make ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- KERNEL_SRC=$TOP/linux all
ls -l msgdma_userio.ko      # about 114 KB
```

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
sudo mkdir -p rootfs/mnt/fat     # the FAT partition's mount point (1-01 Phase 3, board_setup.sh)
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

# SSH host keys: installing ssh above generated them on this PC, so every board flashed
# from the image would share one private key. Delete them; each board makes its own at first boot.
sudo rm -f rootfs/etc/ssh/ssh_host_*
printf '[Unit]\nDescription=Generate SSH host keys on first boot\nConditionPathExists=!/etc/ssh/ssh_host_ed25519_key\nBefore=ssh.service\n\n[Service]\nType=oneshot\nExecStart=/usr/bin/ssh-keygen -A\n\n[Install]\nWantedBy=multi-user.target\n' \
  | sudo tee rootfs/etc/systemd/system/ssh-hostkeys.service >/dev/null
sudo chroot rootfs systemctl enable ssh-hostkeys.service

# unmount
sudo umount rootfs/dev/pts rootfs/dev rootfs/sys rootfs/proc
```

User `terasic` is UID 1000 — every later `chown` into the staging tree uses
`1000:1000`, not the host user.

## 7. Build the boot script

Use the repository's `boot_coredla.txt`. It is the stock script (`boot/uboot.txt`, from rocketboards' `agilex5_uboot.txt`) with two changes in the `mmc0` branch: it loads `golden_top.core.rbf` from the FAT partition into the fabric **before** `bridge enable`, and it adds `mem=768M`, which leaves the top 256 MB of RAM at `0xB000_0000` to the DLA.

```bash
mkdir -p $TOP/uboot-script && cd $TOP/uboot-script
cp $REPO/1-coredla-bringup/02-sdcard-image/boot/boot_coredla.txt .
mkimage -A arm64 -O linux -T script -C none -a 0 -e 0 -n "DE25 Nano boot script" -d boot_coredla.txt boot.scr.uimg
ls -l boot.scr.uimg    # 1380 B
```

The image has no bitstream yet: until [1-01](1-01-fabric-coredla-runbook.md) Phase 3 step 14 copies one to the FAT partition, the script prints `no golden_top.core.rbf - booting anyway` and U-Boot prints `FPGA not ready. Bridge reset aborted!`. Both are expected; §9c keeps that state from crashing the kernel. Do not build the image with the stock `uboot.txt`: it never loads the fabric.

(`mmcroot`, `kernel_addr_r`, `fdt_addr_r` are env defaults from
`include/configs/socfpga_soc64_common.h`. The vendor doc's `uboot_script.its` URL 404s; the plain `mkimage` wrapper gives the same result.)

## 8. Stage the FAT (boot) partition

```bash
cd $TOP/rootfs_build && mkdir -p fatfs
cp $TOP/u-boot/u-boot.itb fatfs/
cp $TOP/linux/arch/arm64/boot/Image fatfs/
cp $TOP/linux/arch/arm64/boot/dts/intel/socfpga_agilex5_de25_nano.dtb fatfs/
cp $TOP/uboot-script/boot.scr.uimg fatfs/
```

**This copy is the step that got missed the first time.** The dtsi source had
the corrected addresses from §3, but the built `.dtb` was never re-copied
into `fatfs/`, so the first image shipped the stale one. After any dtsi
change: `make dtbs`, re-copy, re-bake. Verify what you staged:

```bash
dtc -I dtb -O dts fatfs/socfpga_agilex5_de25_nano.dtb 2>/dev/null \
  | grep -E 'coredla0@|msgdma@200'
# expect: msgdma@20021000, coredla0@20020000
```

## 9. Stage the ext3 (rootfs) partition

### 9a. Kernel modules

```bash
cd $TOP/linux
export ARCH=arm64
export CROSS_COMPILE=aarch64-linux-gnu-
sudo -E make -j$(nproc) modules_install INSTALL_MOD_PATH=$TOP/rootfs_build/rootfs   # -E keeps ARCH
```

### 9b. The out-of-tree module

`modules_install` already put `altera-msgdma.ko` (§4) in place. Add `msgdma_userio.ko` (§4a) under `extra/`, where [1-01](1-01-fabric-coredla-runbook.md) Phase 3 step 22 loads it from:

```bash
KVER=$(cat $TOP/linux/include/config/kernel.release)    # 6.12.11-gd7d192a9ddd9-dirty
R=$TOP/rootfs_build/rootfs
ls $R/lib/modules/$KVER/kernel/drivers/dma/altera-msgdma.ko
sudo install -D -m 644 $TOP/msgdma_userio_module/msgdma_userio.ko $R/lib/modules/$KVER/extra/msgdma_userio.ko
sudo depmod -b $R $KVER
```

Load order matters: `altera-msgdma.ko` before `msgdma_userio.ko`.

### 9c. UIO bind fix

```bash
echo 'options uio_pdrv_genirq of_id=generic-uio' \
  | sudo tee $TOP/rootfs_build/rootfs/etc/modprobe.d/coredla-uio.conf
```

Without it `uio_pdrv_genirq` never binds the `compatible = "generic-uio"` DLA
nodes and the runtime dies at `Failed to open - /dev/uio0`.

Keep `altera_msgdma` from autoloading. The device tree declares the mSGDMA, so udev loads the driver at boot, and its probe reads the mSGDMA registers. With no bitstream on the FAT partition the fabric is empty, the read aborts, and the kernel panics about 10 s into every boot (`Asynchronous SError Interrupt`):

```bash
echo 'blacklist altera_msgdma' \
  | sudo tee $TOP/rootfs_build/rootfs/etc/modprobe.d/no-msgdma-autoload.conf
```

The blacklist stops only the automatic load. `modprobe altera_msgdma` by name still works, and that is how the fabric is brought up: 1-01 Phase 3 step 22, and later `coredla-fpga-up.sh`.

### 9d. `app/` runtime payload (~350 MB)

Built and staged by [1-02b-runtime-build](1-02b-runtime-build.md) (§§5–7) into
`rootfs_build/rootfs/home/terasic/app`, which is what lands in the image. 1-02b does not add the ResNet-50 test files: stage `resnet-50-tf/` here, with the compiled model from [1-01](1-01-fabric-coredla-runbook.md) Phase 3 step 13 and ten Imagenette images as 224×224 BMP files (the board's OpenCV has no JPEG codec). The system `python3` needs Pillow (`python3-pil`, [0-2](../0-setup/0-2-lab-pc-tools.md)):

```bash
source /opt/intel/openvino_2024/setupvars.sh
source /opt/altera/fpga_ai_suite_2025.3.1/dla/bin/init_env.sh
cd /home/<user>/coredla_work && source ./coredla_work.sh
download_imagenette.sh    # AI Suite dla/bin, on PATH after init_env.sh; writes $COREDLA_WORK/demo/imagenette
                          # (it deletes that folder first if it exists)
cd $COREDLA_WORK/demo/imagenette && mkdir -p images
python3 -c "
import glob; from PIL import Image
fs = sorted(glob.glob('imagenette2-160/**/*.JPEG', recursive=True))[:10]
for i, f in enumerate(fs): Image.open(f).convert('RGB').resize((224, 224)).save(f'images/val_{i:08d}.bmp')"

R=$TOP/rootfs_build/rootfs/home/terasic/app/resnet-50-tf
sudo mkdir -p $R/images
sudo cp images/*.bmp $R/images/
sudo cp $TOP/model_prep/compiled/resnet50.bin $R/resnet50_nosoftmax.bin
sudo cp /opt/altera/fpga_ai_suite_2025.3.1/dla/example_architectures/AGX5_Small_NoSoftmax.arch $R/
sudo chown -R 1000:1000 $R
md5sum $R/resnet50_nosoftmax.bin   # a0b0d1feb678106106c3175184d1f89f (1-01 Phase 3 step 13)
```

The image holds:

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
- `resnet-50-tf/` — `resnet50_nosoftmax.bin` (147 MiB, 1-01 Phase 3 step 13),
  `AGX5_Small_NoSoftmax.arch` and `images/` (10 BMP files). A softmax variant is
  not needed for any check.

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

When you rebuild, raise the version number (`sdcard_v2.img`) rather than overwrite an image that you know works.

## 12. Verify before flashing

```bash
sudo losetup -Pf $IMG; LOOP=$(sudo losetup -j $IMG | cut -d: -f1)

sudo mount -o ro ${LOOP}p1 /mnt
ls /mnt                                   # Image, u-boot.itb, boot.scr.uimg, .dtb
dtc -I dtb -O dts /mnt/socfpga_agilex5_de25_nano.dtb 2>/dev/null \
  | grep -E 'coredla0@|msgdma@200'        # msgdma@20021000, coredla0@20020000
sudo umount /mnt

sudo mount -o ro ${LOOP}p2 /mnt
cat /mnt/etc/modprobe.d/coredla-uio.conf /mnt/etc/modprobe.d/no-msgdma-autoload.conf
ls /mnt/lib/modules/*/kernel/drivers/dma/altera-msgdma.ko /mnt/lib/modules/*/extra/msgdma_userio.ko
ls -d /mnt/mnt/fat
ls /mnt/home/terasic/app/libdla_compiled_result.so /mnt/home/terasic/app/hetero_plugin/
ls /mnt/home/terasic/app/resnet-50-tf                  # AGX5_Small_NoSoftmax.arch images resnet50_nosoftmax.bin
ls /mnt/home/terasic/app/resnet-50-tf/images | wc -l   # 10
ls /mnt/etc/ssh/ssh_host_* 2>/dev/null | wc -l     # 0: each board makes its own host keys (§6)
stat -c '%u:%g' /mnt/home/terasic/app/dla_benchmark   # 1000:1000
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

**FPGA configuration.** The image has no `.rbf` in `/lib/firmware` and no bitstream in the FAT partition, so the first boots run with an empty fabric. Any MMIO to `0x2000_0000+` aborts in that state; §9c keeps `altera-msgdma` from touching it. [1-01](1-01-fabric-coredla-runbook.md) Phase 3 step 14 copies the step 1 bitstream to the FAT partition, and from then on the §7 boot script loads it before Linux starts.

`2-remote-lab/04-board-services/board_setup.sh` later moves this to Linux (REPLICATION step 5). It installs `coredla-fpga-up.sh` and `coredla-fpga.service`. They program the fabric through the fpga_manager overlay, wait for `state == operating`, and only then load the modules. It also installs the overlay under the name that `coredla-fpga-up.sh` expects, `my_overlay.dtb`.

**Wi-Fi driver** for the AIC8800D80 dongle: no `aic8800` module in `/lib/modules`. Build and install it with [0-4-board](../0-setup/0-4-board.md) section B (automated), or by hand with [2-04b-board-network-wifi](../2-remote-lab/2-04b-board-network-wifi.md).

**Mender and Tailscale.** See [2-05-mender-ota-tailscale](../2-remote-lab/2-05-mender-ota-tailscale.md).

## Keep the staging tree in step with the board

Work done directly on the live board over ssh never comes back to
`rootfs_build/rootfs`. Reflashing reverts anything applied only on-target —
`app/` updates, patched scripts, network config. Restage into the tree first,
or capture what the board has before you flash.
