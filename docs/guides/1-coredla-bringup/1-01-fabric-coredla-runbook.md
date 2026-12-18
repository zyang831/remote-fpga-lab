# Build the CoreDLA fabric design and run `dla_benchmark`

This runbook takes a DE25-Nano from the Terasic GHRD to a working CoreDLA inference run. It covers REPLICATION step 1 and Part 1 check 2.

**What you get:** a `golden_top.core.rbf` with the CoreDLA IP and an mSGDMA, a board that loads it at boot, and a `dla_benchmark` run that matches ours. Our run did 8 iterations at 2.1033 FPS system and 4.3302 FPS per IP instance, with an IP clock of 100.0000 MHz.

**Time:** about a day. The Quartus compile and the runtime build take several hours each.

**How to read it:** each phase ends with a verification block. Do not start the next phase until it passes. A "Gotcha" under a step is a problem we hit at that step.

## Before you start

Use these exact versions. We built and verified the design only with them.

| Component | Version | Path |
|---|---|---|
| Quartus Prime Pro | 25.3.1 Build 100 12/19/2025 SC Pro Edition | `/home/<user>/altera_pro/25.3.1/quartus` |
| FPGA AI Suite (CoreDLA) | `2025.3.1/20` | `/opt/altera/fpga_ai_suite_2025.3.1` |
| OpenVINO | 2024.6.0 | `/opt/intel/openvino_2024` → `openvino_2024.6.0` |
| Cross compiler | `aarch64-linux-gnu-gcc` 13.3.0 | system |

The target board:

- DE25-Nano rev B, Agilex 5 `A5EB013BB23BE4SCS`, 1 GiB LPDDR4.
- SD boot only: `/dev/mmcblk0p1` is the FAT32 boot partition, `/dev/mmcblk0p2` the ext3 rootfs.
- Console on `ttyS0` at 115200 baud. Login `terasic` / `<BOARD_PASSWORD>`.
- This flow does not use JTAG.

| phase | what it does | where |
|---|---|---|
| 1 | adds the DLA IP and the mSGDMA to the GHRD and builds the bitstream | lab PC |
| 2 | builds the SD card image (with 1-03a) | lab PC |
| 3 | builds the kernel modules, device tree, MMD and runtime, and installs them | lab PC, then board |
| 4 | runs the benchmark | board |

## Phase 1: add the DLA IP to the GHRD and build the bitstream

Working directory for the whole phase: `/home/<user>/quartus_projects/CoreDLA_GHRD`.

1. Unpack the Terasic resource package `DE25-Nano_revB_v.1.0.0_ResourcePackage` (REPLICATION.md section 1) so it sits at `/home/<user>/quartus_projects/DE25_Nano_Resource/DE25-Nano_revB_v.1.0.0_ResourcePackage/`. Step 22 needs its u-boot SPL hex.
2. Copy the Terasic GHRD, unchanged, as the project folder:
   ```bash
   cp -r /home/<user>/quartus_projects/DE25_Nano_Resource/DE25-Nano_revB_v.1.0.0_ResourcePackage/Demonstration/SoC_FPGA/GHRD \
     /home/<user>/quartus_projects/CoreDLA_GHRD
   ```
   Success: the folder holds `golden_top.qpf`, `golden_top.qsf`, `golden_top.v`, `qsys_top.qsys`, `ghrd_timing.sdc`, `jtag.sdc` and `hps_subsys/`.
3. The guides use `/home/<user>/quartus_projects/CoreDLA_GHRD`. Another folder works if you use it in every command of this phase, because step 11 makes `IP_SEARCH_PATHS` in `golden_top.qsf` absolute (`"/home/<user>/quartus_projects/CoreDLA_GHRD/ip/coredla_ip/**/*;/home/<user>/quartus_projects/CoreDLA_GHRD/ip/**/*;hps_subsys/ip/hps_subsys/**/*"`). The Terasic copy still has only `hps_subsys/ip/hps_subsys/**/*`; that is expected until step 11.
4. ```bash
   export QUARTUS_ROOTDIR=/home/<user>/altera_pro/25.3.1/quartus
   export PATH=$QUARTUS_ROOTDIR/bin:$QUARTUS_ROOTDIR/../qsys/bin:$PATH
   source /opt/intel/openvino_2024/setupvars.sh
   source /opt/altera/fpga_ai_suite_2025.3.1/dla/setupvars.sh
   ```
5. ```bash
   cd /home/<user>/quartus_projects/CoreDLA_GHRD
   dla_create_ip \
     --arch /opt/altera/fpga_ai_suite_2025.3.1/dla/example_architectures/AGX5_Small_NoSoftmax.arch \
     --ip_dir /home/<user>/quartus_projects/CoreDLA_GHRD/ip/coredla_ip
   ```
   Produces `ip/coredla_ip/altera_ai_ip/` for arch `AGX5_Small_NoSoftmax_AGX5`
   (`K_VECTOR 16`, `C_VECTOR 16`, `NUM_LANES 1`, `NUM_INTERLEAVED_FEATURES 12`;
   CSR AXI 11-bit address / 32-bit data). Consumed by step 12.
   Expected output includes `A license file could not be found …` and `Building unlicensed
   version.`, then `IP Creation finished`. That is normal: our build was made the same way.
6. ```bash
   mkdir -p ip
   cp /opt/altera/fpga_ai_suite_2025.3.1/dla/platform/agx5_soc_s2m/ip/{address_span_extender_axi_256_hw.tcl,address_span_extender_axi_256.v,f2sdram_adapter_256_hw.tcl} ip/
   ```
   `ip/f2sdram_adapter_256_hw.tcl` is never instantiated — copied for parity only (AI Suite
   2025.3.1 ships no `f2sdram_adapter_256.v`).
7. Give the address span extender a DDR window base:
   ```bash
   sed -i \
     -e "s/^module address_span_extender_axi_256 (/module address_span_extender_axi_256 #(parameter [32:0] WINDOW_BASE = 33'h0B0000000) (/" \
     -e 's/^\(assign m0_a[rw]addr = {1.b0,s0_a[rw]addr}\);$/\1 + WINDOW_BASE;/' \
     ip/address_span_extender_axi_256.v
   cat >> ip/address_span_extender_axi_256_hw.tcl <<'EOF'
   add_parameter WINDOW_BASE std_logic_vector 33 "Physical base of the DDR window the DLA sees at its own address 0."
   set_parameter_property WINDOW_BASE DEFAULT_VALUE 0x0B0000000
   set_parameter_property WINDOW_BASE DISPLAY_NAME "DDR window base"
   set_parameter_property WINDOW_BASE WIDTH 33
   set_parameter_property WINDOW_BASE HDL_PARAMETER true
   EOF
   grep -c WINDOW_BASE ip/address_span_extender_axi_256.v   # must print 3
   ```
   Gotcha: the vendor part is a pure zero-extender with no window register despite its name
   and its documentation; without this edit the DLA reads/writes physical `0x0` instead of
   the DDR carveout. `WINDOW_BASE` must stay equal to the devicetree `mem_start` (Phase 3
   step 3) and to `dla_mmd_get_ddr_size_per_instance()`'s base (Phase 3 step 9).
8. Create `add_coredla_dla.tcl` in the project root with exactly:
   ```tcl
   package require -exact qsys 25.3
   load_system qsys_top.qsys
   add_instance dla altera_ai_ip
   set_instance_parameter_value dla {ARCH_OPTION} {AGX5_Small_NoSoftmax_AGX5}
   add_instance address_span_extender_axi_256_0 address_span_extender_axi_256
   add_connection clk_100.out_clk dla.dla_clk
   add_connection clk_100.out_clk dla.ddr_clk
   add_connection clk_100.out_clk dla.irq_clk
   add_connection clk_100.out_clk address_span_extender_axi_256_0.clock
   add_connection rst_in.out_reset dla.dla_resetn
   add_connection rst_in.out_reset address_span_extender_axi_256_0.reset
   add_connection subsys_hps.lwhps2fpga dla.csr_axi
   set_connection_parameter_value subsys_hps.lwhps2fpga/dla.csr_axi baseAddress {0x00020000}
   add_connection dla.ddr_axi address_span_extender_axi_256_0.s0
   set_connection_parameter_value dla.ddr_axi/address_span_extender_axi_256_0.s0 baseAddress {0x0}
   add_connection address_span_extender_axi_256_0.m0 subsys_hps.f2sdram_adapter_axi4_sub
   set_connection_parameter_value address_span_extender_axi_256_0.m0/subsys_hps.f2sdram_adapter_axi4_sub baseAddress {0x0}
   add_connection subsys_hps.f2h_irq0_in dla.irq_level
   set_connection_parameter_value subsys_hps.f2h_irq0_in/dla.irq_level irqNumber {2}
   save_system
   ```
9. Run it (same shell as step 4):
   ```bash
   qsys-script --quartus-project=golden_top --rev=golden_top \
     --search-path="ip/coredla_ip/**/*,ip/**/*,hps_subsys/ip/hps_subsys/**/*,\$" --script=add_coredla_dla.tcl
   ```
   What it builds: the DLA clocks from `clk_100` (100 MHz; the DLA gets no PLL of its own),
   its CSR at `0x00020000` on the lightweight bridge (size `0x800`, phys `0x2002_0000`), its
   DDR master through the address span extender into `subsys_hps.f2sdram_adapter_axi4_sub`,
   and its interrupt on `f2h_irq0_in` line 2. Success: the command ends without `Error` and
   `grep -c "address_span_extender_axi_256_0\|altera:end=\"dla\." qsys_top.qsys` prints a non-zero count.
   Gotcha: `add_connection a b baseAddress X` is not a valid shorthand; Platform Designer prints
   `Extra arguments ignored` and leaves the address unset. Always use `set_connection_parameter_value`.
10. Shrink the on-chip memory (OCM), keeping the original:
    ```bash
    cp ip/qsys_top/ocm.ip ip/qsys_top/ocm.ip.pre-shrink
    sed -i '/parameterId="memorySize"/,/<\/ipxact:parameter>/ s#<ipxact:value>262144</ipxact:value>#<ipxact:value>32768</ipxact:value>#' ip/qsys_top/ocm.ip
    grep -A3 'parameterId="memorySize"' ip/qsys_top/ocm.ip | grep -c '>32768<'   # must print 1
    ```
    Gotcha: the base GHRD already consumes 358/358 M20K, so the fitter fails with no M20K left
    before the DLA is even placed. The OCM is a JTAG/h2f debug scratchpad — no CoreDLA path
    touches it — and shrinking it frees 112 blocks.
11. Point `golden_top.qsf` at the new IP (sets `IP_SEARCH_PATHS` as in step 3):
    ```bash
    P=/home/$USER/quartus_projects/CoreDLA_GHRD
    sed -i "s#^set_global_assignment -name IP_SEARCH_PATHS .*#set_global_assignment -name IP_SEARCH_PATHS \"$P/ip/coredla_ip/**/*;$P/ip/**/*;hps_subsys/ip/hps_subsys/**/*\"#" golden_top.qsf
    echo "set_global_assignment -name IP_FILE ip/qsys_top/qsys_top_coredla_msgdma.ip" >> golden_top.qsf
    grep -n "IP_SEARCH_PATHS\|qsys_top_dla\|address_span\|coredla_msgdma" golden_top.qsf
    ```
    Success: the absolute `IP_SEARCH_PATHS` line and exactly one `IP_FILE` line each for
    `qsys_top_dla.ip`, `qsys_top_address_span_extender_axi_256_0.ip` (both added by step 9)
    and `qsys_top_coredla_msgdma.ip`.
    Device stays `A5EB013BB23BE4SCS`, family `Agilex 5`, top entity `golden_top`. Do not add
    DLA-specific SDC — `ghrd_timing.sdc` and `jtag.sdc` are unchanged and sufficient.
12. Copy the mSGDMA script from this repository (`<repo>` = the folder where you cloned it):
    ```bash
    cp <repo>/1-coredla-bringup/01-hardware/scripts/add_coredla_msgdma.tcl .
    ```
    It adds `coredla_msgdma` (`altera_msgdma`: `MODE 0`, `DATA_WIDTH 256`,
    `ENHANCED_FEATURES 1`, `RESPONSE_PORT 2`, `BURST_ENABLE 0`, `STRIDE_ENABLE 0`,
    `MAX_BYTE 1048576`, `DATA_FIFO_DEPTH 64`, `DESCRIPTOR_FIFO_DEPTH 128`,
    `TRANSFER_TYPE Unaligned Accesses`) on `clk_100` / `rst_in`, CSR at `0x00021000` and
    descriptor slave at `0x00021020` on `subsys_hps.lwhps2fpga`, both masters into
    `subsys_hps.f2sdram_adapter_axi4_sub` at `0x0`, and `csr_irq` on `f2h_irq0_in` line 3.
    Every value here is load-bearing:
    - No mSGDMA in the fabric at all ⇒ the MMD never enumerates (`mmd_device.h:51 bValid()`
      requires `/dev/msgdma_coredla<N>`) and asserts on `numInstances_`.
    - `TRANSFER_TYPE` must be `Unaligned Accesses`. Gotcha: with `Aligned Accesses` on a
      256-bit path the low address bits are silently dropped and transfers "succeed" while
      moving the wrong bytes (`msgdma_userio` buffers are only 16-byte aligned; a source at
      `0xb0001000` gave 32/32 bytes correct, the same +16 or +4 gave 0/32).
    - `BURST_ENABLE = 0`. Gotcha: the Avalon-MM masters are bridged to AXI4
      (`f2sdram_adapter_axi4_sub`); AXI forbids a burst crossing 4 KiB, Avalon has no such
      rule, and the generated bridge does not split. With bursts on, a transfer starting at
      `+0xF00` corrupts from `0x1000` onward.
    - `MAX_BYTE = 1048576` gives `LENGTH_WIDTH = 21`, i.e. a 1 MB hardware descriptor limit,
      which is what the bitstream we verified contains. It is safe only in combination with the
      256 KB software chunking in Phase 3 step 6 — remove the chunking and descriptors will
      exceed `LENGTH_WIDTH` and truncate silently. Keep `MAX_BYTE` at this value.
    - `irqNumber 3` on `f2h_irq0_in`. The F2H base is GIC **SPI 17**, so line 3 = **SPI 20**
      (INTID 52). Gotcha: guessing SPI 19 here produced a hard lockup and watchdog reset the
      moment the mSGDMA interrupt fired.
13. ```bash
    qsys-script --quartus-project=golden_top --rev=golden_top --script=add_coredla_msgdma.tcl
    ```
    Without `--quartus-project`, Platform Designer creates a stray `add_coredla_msgdma.qpf`
    project and a second run fails with `Cannot create a new Quartus project`.
    Gotcha: if you ever change mSGDMA parameters that alter the port list (`BURST_ENABLE` is
    one), editing `ip/qsys_top/qsys_top_coredla_msgdma.ip` by hand is not enough —
    `qsys_top.qsys` caches the generic component's port list and the compile dies with
    `Error (13305): can't find port "mm_read_burstcount"`. Use `remove_instance
    coredla_msgdma` and re-run this script. Value-only changes that touch no port
    (`MAX_BYTE` is one) may be substituted directly in the `.qsys` and `.ip`.
14. ```bash
    qsys-generate qsys_top.qsys --synthesis=VERILOG --quartus-project=golden_top.qpf \
      --search-path="ip/coredla_ip/**/*,ip/**/*,hps_subsys/ip/hps_subsys/**/*,\$"
    ```
    Produces `qsys_top/synth/qsys_top.v`. Consumed by step 21.
15. Confirm the generated wrapper before compiling: the `qsys_top_coredla_msgdma`
    instantiation must have **no** `mm_read_burstcount` / `mm_write_burstcount` ports,
    `csr_address` width 3, `descriptor_slave_writedata` 256-bit, `mm_read`/`mm_write` data
    256-bit with 32-bit addresses.
    Gotcha: `qsys-generate` (and `qsys-script` in steps 9 and 13) can hang at 0 % CPU (wedged
    JVM; seen with the network saturated). Kill orphaned `qsys-generate`/`qsys-script`/`java`
    processes — they also block "Run task: IP Generation" inside a later `quartus_sh` run —
    then move `dni/` aside as in step 17 before re-running, or the re-run fails with
    `Error: Unknown device part A5EB013BB23BE4SCS`. If the previously emitted HDL already
    checks out, skip regeneration.
16. Confirm the built IRQ mapping in `qsys_top/synth/qsys_top.v` and
    `qsys_top/altera_irq_mapper_2001/synth/*.sv`: `sender_irq[0]=dipsw_pio`,
    `[1]=button_pio`, `[2]=dla.irq_level`, `[3]=coredla_msgdma`.
17. If a previous compile or a killed Platform Designer run left a stale Quartus Pro database,
    move `dni/` aside (do not delete) and let it regenerate: `mv dni dni.stale`.
    Gotcha: a stale `dni/` pointing at a deleted `qdb/` aborts the compile before any stage
    with `Error (22912) … DDM_T::verify_token : Cannot identify the client`.
18. Only if your project folder is a git repository (the step 2 copy is not): if you cleared
    build state with `rm -rf`, restore `tmp-clearbox/`: `git checkout -- tmp-clearbox`.
    Gotcha: unlike `qdb/`, `db/` and `incremental_db/`, `tmp-clearbox/` (78 `.tdf` files) is
    tracked in git and not gitignored; deleting it makes the DDM error above instant.
19. ```bash
    quartus_sh --flow compile golden_top > compile.log 2>&1
    ```
    Gotcha: never pipe this command (e.g. into `head`) — the pipe SIGPIPEs Quartus, `$?`
    reports the pipe's status, and a killed compile looks like exit 0 while the `.sof` stays
    stale. Redirect to a log and check the `.sof` timestamp.
20. Expected reports in `output_files/`: `golden_top.fit.summary` — ALM 35,054/46,800 (75 %),
    M20K 249/358 (70 %), DSP 32/188, PLL 2/11; `golden_top.sta.summary` — worst setup slack
    **+1.844** on `pll_inst|iopll_0_outclk0`, TNS 0.000, no violations.
    A rebuild from the same sources can place differently: our replication run got 33,744 ALM
    (72 %), slack +1.708 and a 3293184 B `core.rbf`, and it passed every later check. M20K, DSP
    and PLL counts must match; the ALM count and slack only need to be close and positive.
21. Artifact: `output_files/golden_top.sof` (md5 of our build
    `ecd331a8c550b5f5702cfd8c40a62a73`). Consumed by step 22 only.
22. ```bash
    quartus_pfg -c -o hps=on \
      -o hps_path=/home/<user>/quartus_projects/DE25_Nano_Resource/DE25-Nano_revB_v.1.0.0_ResourcePackage/Demonstration/SoC_FPGA/GHRD/software/u-boot/spl/u-boot-spl-dtb.hex \
      output_files/golden_top.sof output_files/golden_top.rbf
    ```
    Emits `output_files/golden_top.core.rbf` (3342336 B, md5 of our build
    `e8870f9adbc459d07df904b60a78ada4`) plus `golden_top.hps.rbf` and
    `golden_top_hps_auto.sof`. **Only `golden_top.core.rbf` is deployed** — it is consumed by
    Phase 3 step 14. `golden_top_hps.jic` / QSPI / RSU are not part of this board's boot path.

**Phase 1 verification.** The mSGDMA parameters actually inside the bitstream must match the
tcl — read them out of the synthesis report that produced this `.sof`, not out of the sources:

```bash
grep -E 'BURST_ENABLE|STRIDE_ENABLE|UNALIGNED_ACCESSES_ENABLE|ENHANCED_FEATURES|RESPONSE_PORT|DATA_FIFO_DEPTH|DESCRIPTOR_FIFO_DEPTH|LENGTH_WIDTH' \
  output_files/golden_top.syn.rpt
```
Required: `BURST_ENABLE = 0`, `STRIDE_ENABLE = 0`, `UNALIGNED_ACCESSES_ENABLE = 1`,
`ENHANCED_FEATURES = 1`, `RESPONSE_PORT = 2`, `DESCRIPTOR_FIFO_DEPTH = 128`,
`LENGTH_WIDTH = 21`. Read them in the `coredla_msgdma` rows: other IP has similar names
(`*_BURST_LENGTH_WIDTH`, `AXI_BURST_*`) that the grep also prints. The 2025.3.1 report has no
`DATA_FIFO_DEPTH` row for the mSGDMA (only `DATA_FIFO_DEPTH_DERIVED`); check
`DATA_FIFO_DEPTH` = 64 in `ip/qsys_top/qsys_top_coredla_msgdma.ip` instead. Together with the
step 20 fit/timing numbers this proves the phase.

## Phase 2: the SD card image

Build the SD card image with [1-03a-sdcard-image-guide](1-03a-sdcard-image-guide.md) (REPLICATION step 3), flash it, and boot the board from it. 1-03a does Phase 3 steps 1-7 (kernel config, device tree, both msgdma modules) as part of the image build, so skip them: they stay below as the reference for what the image contains. Do steps 8-13 on the lab PC (1-02b runs 8-12 for you), then the "Board: deploy" steps.

## Phase 3: enable the runtime

### Host: kernel modules and device tree

Done by 1-03a §3-§4a. Read on only to change an existing kernel tree by hand.

1. Edit `de25_nano_bringup/linux/arch/arm64/boot/dts/intel/socfpga_agilex5.dtsi` and append
   (~line 1254) exactly (this is `1-coredla-bringup/02-sdcard-image/patches/socfpga_agilex5.dtsi.patch`):
   ```dts
   coredla_msgdma: msgdma@20021000 {
       status = "okay";
       compatible = "altr,socfpga-msgdma";
       reg = <0x20021000 0x00000020>, <0x20021020 0x00000020>;
       reg-names = "csr", "desc";
       interrupt-parent = <&intc>;
       interrupts = <0 20 4>;              /* SPI 20 */
       #dma-cells = <1>;
   };

   msgdma_coredla0 {
       status = "okay";
       compatible = "intel,msgdma-userio-1.0";
       #address-cells = <2>;
       mem_start = <0x00000000 0xB0000000>;
       mem_end   = <0x00000000 0xBFFFFFFF>;
       reg-names = "emif";
       dmas = <&coredla_msgdma 0>;
       dma-names = "rx-tx";
   };

   coredla0@20020000 {
       status = "okay";
       compatible = "generic-uio";
       reg = <0x20020000 0x00000800>;
   };
   ```
   Addresses are the LWH2F view: bridge base `0x2000_0000` + the Platform Designer offsets
   from Phase 1 (`0x20000` DLA CSR, `0x21000` mSGDMA CSR, `0x21020` descriptor slave).
   `mem_start`/`mem_end` are the 256 MB DLA carveout and must equal Phase 1 step 7's
   `WINDOW_BASE`.
   Gotcha: the DLA block sits above `0x20000` because this board's `lwhps2fpga` window already
   holds `subsys_periph.pb_cpu_0_s0` at `0x0`–`0x1FFFF`. The AI Suite's own
   `coredla-agilex5-dts.patch` ignores that and describes another design: do not use it.
   `drivers/dma/altera-msgdma.c` itself is **not** modified.
2. ```bash
   cd /home/<user>/coredla_work/de25_nano_bringup/linux
   scripts/config --module CONFIG_ALTERA_MSGDMA
   scripts/config --module CONFIG_UIO_PDRV_GENIRQ
   make ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- syncconfig
   ```
   Gotcha: `make syncconfig` is mandatory — `scripts/config` does not regenerate
   `include/config/auto.conf`, and without it the module build silently produces nothing.
3. ```bash
   make ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- -j$(nproc) M=drivers/dma modules
   ```
   Produces `drivers/dma/altera-msgdma.ko`. Consumed by step 14.
4. ```bash
   make ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- dtbs
   ```
   Produces `arch/arm64/boot/dts/intel/socfpga_agilex5_de25_nano.dtb`, 24826 B, md5
   `f432d939dcdab3e18cb4c8a8536ec828`. Consumed by step 14.
5. ```bash
   mkdir -p /home/<user>/coredla_work/de25_nano_bringup/msgdma_userio_module
   cp <repo>/1-coredla-bringup/02-sdcard-image/kernel-module/* \
      /home/<user>/coredla_work/de25_nano_bringup/msgdma_userio_module/
   ```
   The repository copy already carries the step 6 patch (and later fixes: its
   `msgdma_userio_chr.c` is 17629 B). The vendor original is
   `/opt/altera/fpga_ai_suite_2025.3.1/dla/hps/ed4/yocto/meta-altera-fpga-coredla/recipes-drivers/msgdma-userio/files/`.
6. What the patch in `msgdma_userio_chr.c` does (vendor file 13824 B → first patched version 17075 B): add
   `msgdma_userio_xfer_sg()` with `#define MSGDMA_USERIO_MAX_CHUNK (256 * 1024)`, per-sg-entry
   submit **and** wait, and an EMIF offset that advances per entry —
   `len = min_t(size_t, remaining, MSGDMA_USERIO_MAX_CHUNK)` (lines 254 / 297); route both the
   read path (line 374) and the write path (line 412) through it.
   Gotcha (two distinct bugs, one patch): `dmaengine_prep_slave_sg()` reuses `cfg->dst_addr`
   for every descriptor (`altera-msgdma.c:428`) — Altera assumes an SMMU coalesces the sg
   list, but this mSGDMA sits outside it, so round trips passed to 1 KB and failed from 4 KB
   up until each entry got its own advancing offset. And `msgdma_start_transfer()` issues only
   the head of `pending_list` plus its `tx_list`, so independently submitted descriptors are
   stranded and `dma_sync_wait` times out — hence submit-and-wait per entry, never batch.
   Gotcha: the 256 KB cap is also the only guard against over-length descriptors on the
   `MAX_BYTE = 1 MB` fabric — `altera-msgdma` will not split for you
   (`MSGDMA_MAX_TRANS_LEN = U32_MAX`, `altera-msgdma.c:26,424`) and a 2 MiB coalesced sg entry
   has been observed (`DMA Failed at sg entry 1/3 len=2097152`). Do not remove it.
7. ```bash
   cd /home/<user>/coredla_work/de25_nano_bringup/msgdma_userio_module
   make ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- \
        KERNEL_SRC=/home/<user>/coredla_work/de25_nano_bringup/linux all
   ```
   The Makefile's target is `all`; `modules` fails with `No rule to make target 'modules'`.
   Produces `msgdma_userio.ko`, about 114 KB (113866 B from the repository source; 113712 B,
   md5 `abf501582ac08ff2ce377016bb4bf01f`, from the first patched version). Consumed by step 14.

### Host: MMD, runtime and model

8. Create the working tree `/home/<user>/coredla_work` from the AI Suite. This copies the
   vendor `runtime/` and `demo/` and writes `coredla_work.sh` and `build_version.txt`:
   ```bash
   source /opt/intel/openvino_2024/setupvars.sh
   source /opt/altera/fpga_ai_suite_2025.3.1/dla/bin/init_env.sh
   mkdir -p /home/<user>/coredla_work && cd /home/<user>/coredla_work
   [ -d runtime ] || source dla_init_local_directory.sh
   source ./coredla_work.sh
   ```
   Our tree was a git repository of that copy (the FPGA plugin build string on our board is
   `main-cd9e664793`); `git init` it if you want to keep the step 9 patch as a commit.
   `coredla_work.sh` gates on `build_version.txt` matching
   `/opt/altera/fpga_ai_suite_2025.3.1/dla/build_version.txt` — both must read `2025.3.1/20`.
9. Patch four files under `/home/<user>/coredla_work/runtime`:
   - `create_hps_image.sh` — add `agilex5_de25_nano` to the machine whitelist and usage text.
   - `CMakeLists.txt` — `agilex5_de25_nano` sets `-DHPS_AGX5`, plus a new block setting
     `-DHPS_DE25_NANO` for that machine only.
   - `coredla_device/mmd/hps_platform/host/acl_hps.cpp`, under `#ifdef HPS_DE25_NANO`:
     `dla_mmd_get_ddr_size_per_instance()` returns `1ULL << 28` (256 MB, generic AGX5 default
     is `1ULL << 29` and runs the DDR window past the carveout into kernel memory);
     `dla_mmd_get_coredla_clock_freq()` returns `100` (the DLA shares `clk_100`; the generic
     200 MHz reports throughput at 2× the real rate); `dla_mmd_get_ddr_clock_freq()` returns
     `200`. For every machine (no `#ifdef`): return `-1` from `AOCL_MMD_BOARD_NAMES` when the
     board-name list is empty (an empty list was being reported as success), and return `-1`
     — not `FAILURE`, which is `1` and passes `mmd_wrapper.cpp:47`'s `handle < 0` test — when
     adding the device fails in `aocl_mmd_open`.
     The 200 MHz DDR clock is the generic AGX5 default, not measured on the DE25-Nano. It
     affects only the reported bandwidth.
   - `coredla_device/mmd/hps_platform/host/mmd_device.cpp` — derive the DMA device name with
     `glob("/dev/msgdma_coredla*")` (add `#include <glob.h>`) instead of building it from the
     UIO index (CoreDLA is not always `uio0`). Take the first match (the board has one), and
     `LOG_ERR` when nothing matches.
10. ```bash
    cd /home/<user>/coredla_work/runtime
    ./build_hpspackages.sh -sb
    ```
    Builds the ARM prerequisites into `runtime/hps_packages/armcpu_package/` (OpenCV 4.8.0,
    gflags 2.2.2, boost, pugixml). Consumed by step 12.
11. ```bash
    python3 -m venv /home/<user>/coredla_work/runtime/.cmake_venv
    /home/<user>/coredla_work/runtime/.cmake_venv/bin/pip install cmake==3.31.10
    ```
    Gotcha: system CMake 3.28.3 cannot read the v10 `CMakePresets.json`, and CMake 4.x rejects
    `cmake_minimum_required(VERSION 2.8.12)`. 3.31.10 is the version that works.
12. ```bash
    source /opt/intel/openvino_2024/setupvars.sh
    source /opt/altera/fpga_ai_suite_2025.3.1/dla/bin/init_env.sh
    export PATH=/home/<user>/coredla_work/runtime/.cmake_venv/bin:$PATH
    cd /home/<user>/coredla_work/runtime
    ./build_runtime.sh -hps_platform -hps_machine=agilex5_de25_nano
    ```
    Gotcha: `-hps_machine` must be `agilex5_de25_nano`. Any other value (e.g.
    `agilex5_mk_a5e065bb32aes1`) builds cleanly but never defines `-DHPS_DE25_NANO`, so the
    binary silently uses the generic AGX5 DDR size and clock from step 9.
    Produces `runtime/build_Release/coredla_device/mmd/hps_platform/libhps_platform_mmd.so`
    (md5 `1c0dbd3b7453c80ae9cd76a0e37d73de`) and
    `runtime/build_Release/dla_benchmark/dla_benchmark`. Both consumed by step 15.
    Expect `Warning: using polling instead of interrupts` in the build log —
    `OPT_RUNTIME_POLLING=true` is forced for `--hps_platform`, so the DLA's own UIO interrupt
    is never armed.
13. Compile the model:
    ```bash
    source /opt/intel/openvino_2024/setupvars.sh
    source /opt/altera/fpga_ai_suite_2025.3.1/dla/bin/init_env.sh
    cd /home/<user>/coredla_work/de25_nano_bringup/model_prep
    dla_compiler \
      --march /opt/altera/fpga_ai_suite_2025.3.1/dla/example_architectures/AGX5_Small_NoSoftmax.arch \
      --network-file models_ir/public/resnet-50-tf/FP32/resnet-50-tf.xml \
      --foutput-format dla_compiled_result --o compiled/resnet50.bin --fdisplay-device
    ```
    The IR comes from the Open Model Zoo tools in a venv with `openvino-dev==2024.6.0`. Run
    this first; the venv is also `OPENVINO_PY` in `lab.env` (its default path is used here):
    ```bash
    V=/home/<user>/build-openvino-dev/openvino_env
    python3 -m venv $V
    $V/bin/pip install 'openvino-dev[tensorflow2]==2024.6.0'   # the converter needs TensorFlow
    mkdir -p /home/<user>/coredla_work/de25_nano_bringup/model_prep/compiled
    cd /home/<user>/coredla_work/de25_nano_bringup/model_prep
    $V/bin/omz_downloader --name resnet-50-tf -o models_ir
    $V/bin/omz_converter --name resnet-50-tf -d models_ir -o models_ir --precisions FP32 --mo $V/bin/mo
    ```
    Without `--mo`, `omz_converter` fails with `Unable to locate Model Optimizer`.
    The `dla_compiler` command above produces `compiled/resnet50.bin`, 154273176 B, md5
    `a0b0d1feb678106106c3175184d1f89f` — this is the file that runs on the board, renamed to
    `resnet50_nosoftmax.bin`. Consumed by step 15 and Phase 4.
    (`compiled/resnet50_nofold.bin` — same command plus `--ffolding-option 0` — is for
    `streaming_inference_app` and was not used in our run.)

### Board: deploy

The board is booted from the Phase 2 card; reach it over the serial console (`ttyS0`, 115200,
`terasic` / `<BOARD_PASSWORD>`) or `scp` if the network is up.

14. Copy `golden_top.core.rbf` (Phase 1 step 22) to the board's `/tmp/`. With an image from
    1-03a the device tree and both modules are already on the card; copy
    `socfpga_agilex5_de25_nano.dtb` (step 4), `msgdma_userio.ko` (step 7) and
    `altera-msgdma.ko` (step 3) too only if you changed them since. Then:
    ```bash
    K=6.12.11-gd7d192a9ddd9-dirty
    sudo mkdir -p /mnt/fat
    sudo mountpoint -q /mnt/fat || sudo mount /dev/mmcblk0p1 /mnt/fat
    [ -f /mnt/fat/golden_top.core.rbf ] && [ ! -f /mnt/fat/golden_top.core.rbf.orig ] && sudo cp -a /mnt/fat/golden_top.core.rbf /mnt/fat/golden_top.core.rbf.orig
    [ -f /mnt/fat/socfpga_agilex5_de25_nano.dtb.orig ] || sudo cp -a /mnt/fat/socfpga_agilex5_de25_nano.dtb /mnt/fat/socfpga_agilex5_de25_nano.dtb.orig
    sudo cp /tmp/golden_top.core.rbf /mnt/fat/golden_top.core.rbf
    # only if you copied them:
    sudo cp /tmp/socfpga_agilex5_de25_nano.dtb /mnt/fat/socfpga_agilex5_de25_nano.dtb
    sudo install -D -m 644 /tmp/msgdma_userio.ko /lib/modules/$K/extra/msgdma_userio.ko
    sudo install -m 644 /tmp/altera-msgdma.ko /lib/modules/$K/kernel/drivers/dma/altera-msgdma.ko
    sudo depmod -a
    ```
    (If the network is down, ship each `.ko` as `base64 -w 76` streamed over the serial
    console into a board-side heredoc, `base64 -d`, then `md5sum`-verify before installing.)
15. With an image from 1-03a, `/home/terasic/app` is already staged (1-02b §6-7 and 1-03a §9d);
    check it and go on to step 16. Otherwise stage `/home/terasic/app` (≈350 MB): `dla_benchmark` and `libhps_platform_mmd.so` from
    step 12, `dla_benchmark.sh`, `plugins.xml`, the OpenVINO/OpenCV runtime libraries,
    `sdklibs/`, and `resnet-50-tf/` containing `resnet50_nosoftmax.bin` (= step 13's
    `compiled/resnet50.bin`), `AGX5_Small_NoSoftmax.arch` (copied from
    `/opt/altera/fpga_ai_suite_2025.3.1/dla/example_architectures/`) and `images/`.
    Gotcha: the board rootfs is Ubuntu 22.04 (glibc 2.35) while the Yocto-SDK-linked binaries
    need glibc 2.38 (`GLIBC_2.38`), so `app/sdklibs/` must carry the SDK loader and libraries and the
    binaries must be launched through it —
    `./sdklibs/ld-linux-aarch64.so.1 --library-path ./sdklibs:. ./dla_benchmark`.
    The loader and libraries for `sdklibs/` come from the sysroot (`armv8-2a-poky-linux`) of
    the Yocto SDK built in [1-02a-yocto-sdk-build](1-02a-yocto-sdk-build.md). `images/` holds
    10 input images for `dla_benchmark`, as 224×224 BMP files (the board's OpenCV has no JPEG
    codec). We used ImageNet validation images (`val_00000000.bmp` …). Without ImageNet, take
    the first 10 Imagenette images with the commands in [1-03a](1-03a-sdcard-image-guide.md)
    §9d (`download_imagenette.sh` is in the AI Suite's `dla/bin`, not in `demo/`); that block
    also stages `resnet-50-tf/` into a 1-03a image.
    The IP-side figures of Phase 4 do not depend on the image content. Copy the finished
    `app/` folder to the board with `scp -r` (the board has no `rsync`).
16. ```bash
    echo 'options uio_pdrv_genirq of_id=generic-uio' | sudo tee /etc/modprobe.d/coredla.conf
    printf 'uio_pdrv_genirq\naltera_msgdma\nmsgdma_userio\n' | sudo tee /etc/modules-load.d/coredla.conf
    ```
    Gotcha: without the `of_id=generic-uio` option `uio_pdrv_genirq` never binds
    `compatible = "generic-uio"` and the runtime fails with `Failed to open - /dev/uio0`.
    (A 1-03a image already has the same line in `coredla-uio.conf`; the duplicate is harmless.)
    Load order matters: `uio_pdrv_genirq`, then `altera_msgdma`, then `msgdma_userio`.
    On a 1-03a image the `blacklist altera_msgdma` line (1-03a §9c) also stops this boot-time
    load: step 22 loads it by name after every boot.
17. A 1-03a image already boots with this script (1-03a §7): skip steps 17 and 18. For another
    image, build and install the boot script that loads the bitstream. On the host:
    ```bash
    cd /home/<user>/coredla_work/de25_nano_bringup/uboot-script
    mkimage -A arm64 -O linux -T script -C none -n "DE25 Nano boot script" \
            -d boot_coredla.txt boot.scr.uimg
    ```
    `boot_coredla.txt` (1308 B, in the repository at
    `1-coredla-bringup/02-sdcard-image/boot/boot_coredla.txt`) is the stock script with exactly two changes in the `mmc0`
    branch — the `fatload`/`fpga load` block placed **before** `bridge enable`, and `mem=768M`
    in `bootargs`:
    ```
    if test ${target} = "mmc0"; then
    	echo "Found kernel in mmc0";
    	mmc rescan;
    	if fatload mmc 0:1 0x90000000 golden_top.core.rbf; then
    		if fpga load 0 0x90000000 ${filesize}; then
    			echo "FPGA core configured";
    		else
    			echo "FPGA load FAILED - booting anyway";
    		fi;
    	else
    		echo "no golden_top.core.rbf - booting anyway";
    	fi;
    	bridge enable;
    	fatload mmc 0:1 ${kernel_addr_r} Image;
    	fatload mmc 0:1 ${fdt_addr_r} socfpga_agilex5_de25_nano.dtb;
    	setenv bootargs "console=ttyS0,115200 root=${mmcroot} rw rootwait mem=768M";
    	booti ${kernel_addr_r} - ${fdt_addr_r};
    	exit;
    fi
    ```
    Output is 1380 B (deployed md5 `57f6b60e99cb4409f9486e6b8e3d842d`; only the 64-byte uImage
    header's timestamp and CRCs vary between rebuilds).
    `mem=768M` is what puts the top 256 MB of the 1 GiB board at `0xB000_0000` for the DLA
    carveout; the kernel then owns up to `0xAFFF_FFFF` and sees 683 MB usable.
    Gotcha: do not use the stock `boot/uboot.txt` (1044 B) or its `boot.scr.uimg`: it has no
    `fpga load` and no `mem=`.
18. Install it on the board, preserving the stock script:
    ```bash
    [ -f /mnt/fat/boot.scr.uimg.bak ] || sudo cp -a /mnt/fat/boot.scr.uimg /mnt/fat/boot.scr.uimg.bak
    sudo cp /tmp/boot.scr.uimg /mnt/fat/boot.scr.uimg
    sudo sync
    ```
19. ```bash
    sudo dd if=/dev/zero of=/swapfile bs=1M count=2048 status=progress && sudo chmod 600 /swapfile
    sudo mkswap /swapfile && sudo swapon /swapfile
    echo '/swapfile none swap sw 0 0' | sudo tee -a /etc/fstab
    ```
    Gotcha: with `mem=768M` only 683 MB is usable and `dla_benchmark` peaks around 475 MB RSS —
    without swap it gets OOM-killed. `fallocate` does not work here: the rootfs is ext3
    (`fallocate failed: Operation not supported`). Writing 2 GB to the card takes a few minutes.
20. ```bash
    sed -i "s/libopenvino_intel_cpu_plugin.so/libopenvino_arm_cpu_plugin.so/" ~/app/plugins.xml
    ```
    Gotcha: the shipped `plugins.xml` hardcodes the x86 CPU plugin.
21. ```bash
    sudo umount /mnt/fat && sudo reboot
    ```
    u-boot now does `fatload mmc 0:1 0x90000000 golden_top.core.rbf` → `fpga load 0 …` →
    `bridge enable` → load DTB → `booti`. The bitstream comes from the FAT partition, not from
    the FIT image, not from JTAG, not from the Linux fpga_manager.
22. After every boot or module reload:
    ```bash
    sudo rmmod msgdma_userio; sudo rmmod altera_msgdma
    sudo modprobe altera_msgdma
    sudo insmod /usr/lib/modules/$(uname -r)/extra/msgdma_userio.ko
    sudo chmod 660 /dev/msgdma_coredla0 /dev/uio0
    sudo chgrp terasic /dev/msgdma_coredla0 /dev/uio0
    ```
    Gotcha: reloading **both** modules in this dependency order is the recovery for a wedged
    DMA engine (`altera-msgdma 20021000.msgdma: dma_sync_wait: timeout!` → `DMA Failed at sg
    entry …` → a `WriteToDDR` assertion while loading the 150 MB weights). Once the engine
    stalls, `dmaengine_terminate_sync()` → `msgdma_reset()` does not recover `altera-msgdma`'s
    internal state, and even a 4 KB transfer then hangs the full 5 s timeout. What triggers
    the initial stall is unknown; the recovery is reliable.
    Gotcha: there is no udev rule — `/dev/uio0` and `/dev/msgdma_coredla0` come back root-only
    after every load, so the `chmod`/`chgrp` must be repeated each time.
    Gotcha: `/sys/class/fpga_manager/fpga0/state` reads `unknown` even with the fabric live,
    because u-boot's `fpga load` bypasses the Linux fpga_manager. Never gate on it.
    Gotcha: `/sys/class/uio/uio0/maps/map0/size` reads `0x1000`, not the DT's `0x800` — UIO
    rounds up to a page. Expected, not a fault.

**Phase 3 verification.** Read the DLA's CSR identity through the UIO node — this proves the
fabric is configured with *this* CoreDLA design and that the UIO binding, the address map and
the bitstream delivery path all work:

```bash
sudo python3 -c "
import mmap,os
f=os.open('/dev/uio0',os.O_RDONLY)
m=mmap.mmap(f,0x1000,prot=mmap.PROT_READ)
print(m[0x10:0x20]); print(m[0x30:0x50])"
```
Required: `b'2025.3.1/20\x00\x00\x00\x00\x00'` and `AGX5_Small_NoSoftmax`. Alongside it,
`cat /sys/class/uio/uio0/name` must print `coredla0@20020000` (after REPLICATION step 5 the
DLA nodes come from an overlay and it prints `coredla0@20000`; `maps/map0/addr` is
`0x20020000` either way), `grep msgdma /proc/interrupts`
must show `GICv3  52 Level  20021000.msgdma` with a nonzero and rising count, and
`ls -l /dev/msgdma_coredla0` must show `crw-rw---- root terasic` (511:0).

## Phase 4: run the benchmark on the board

1. ```bash
   export COREDLA_ROOT=/home/terasic/app
   cd ~/app
   ```
2. ```bash
   ./dla_benchmark.sh \
     -cm resnet-50-tf/resnet50_nosoftmax.bin \
     -arch_file resnet-50-tf/AGX5_Small_NoSoftmax.arch \
     -plugins ./plugins.xml \
     -i resnet-50-tf/images \
     -d HETERO:FPGA,CPU -niter 8 -api sync
   ```
   Use `./plugins.xml` — the one edited in Phase 3 step 20. (Some in-tree documentation shows
   `-plugins ./plugins_arm.xml`; that is not what our run used.)
   `Import model took` ≈ 76 s for the 154 MB compiled model — that is normal, not a hang.

**Phase 4 verification.** The run must reach `[Step 12/12] Dumping the output values` having
printed `Runtime arch check passed` and `Runtime build version check passed`, and its
`[Step 11/12]` statistics must match our result on the IP-side figures. They are
fabric-determined: runs of one bitstream agree to four significant figures, and another
build of the same design agrees within 0.1 % (our replication: 1848.4591 ms, 4.3279 FPS):

```
count:             8 iterations
IP duration:       1847.4772 ms
IP throughput per instance: 4.3302 FPS
IP clock frequency measurement: 100.0000 MHz
number of hardware instances: 1
```
System-side figures move with host CPU scheduling (`system duration` 3776–3886 ms, `latency`
468–475 ms, `system throughput` 2.10–2.13 FPS). Afterwards, the `20021000.msgdma` count in
`/proc/interrupts` must have risen (by a few thousand per 8-iteration run: we saw 1943 to 4541 for identical runs) and `dmesg` must contain no
`dma_sync_wait: timeout!`.
