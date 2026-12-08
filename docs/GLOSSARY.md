# Glossary

Terms, file types and IDs used in the guides, in alphabetical order within each section.

## Hardware and FPGA

| term | meaning |
|---|---|
| Agilex 5 | the Altera FPGA family on the DE25-Nano board |
| `.arch` file | DLA architecture file. It sets the size and features of the CoreDLA instance, for example `AGX5_Small_k16c16_sb20480`. The compiler and the bitstream must use the same one. |
| `AGX5_Small_NoSoftmax` | the CoreDLA architecture of the Part 1 design, without a camera |
| `AGX5_Small_k16c16_sb20480` | the custom CoreDLA architecture of the Part 2 camera design: k16, c16, stream buffer 20480 |
| bitstream | the configuration that programs the FPGA fabric. On this board it is a `.core.rbf` file. |
| `.core.rbf` | raw binary file of the FPGA core (fabric) configuration. The HPS loads it at run time. |
| CoreDLA | Altera's deep-learning accelerator IP. It runs in the FPGA fabric and comes with the FPGA AI Suite. |
| DE25-Nano | the Terasic development board with an Agilex 5 SoC |
| DLA | short for the CoreDLA accelerator |
| device tree, `.dtb` | the hardware description that the Linux kernel reads at boot |
| device-tree overlay, `.dtbo` | a device-tree fragment applied at run time. It tells the kernel which devices a new bitstream adds. The sources are `2-remote-lab/04-board-services/overlay_*.dts`. |
| fabric | the programmable logic part of the FPGA, as opposed to the HPS |
| GHRD | Golden Hardware Reference Design. Terasic's base Quartus design for the board. Our designs start from it. |
| HPS | Hard Processor System. The Arm cores on the Agilex 5 that run Linux. |
| idle design | the CoreDLA bitstream that the board returns to after a student session or a failed update |
| mSGDMA | modular scatter-gather DMA IP. It moves data between the HPS memory and the DLA. |
| QSPI | the board's flash memory that can hold a bitstream for boot-time configuration |
| SDM | Secure Device Manager. The block in the FPGA that loads bitstreams. |
| UIO | Linux userspace I/O. The runtime reaches the DLA registers through `/dev/uio*` devices. |

## Software and runtime

| term | meaning |
|---|---|
| `dla_benchmark` | the FPGA AI Suite tool that runs a compiled graph on the board and reports timing. Part 1 check 2 uses it. |
| `dla_compiler` | the FPGA AI Suite compiler. It turns OpenVINO IR into a `graph.bin` for one `.arch`. |
| `dla-server` | our inference server on the board (`2-remote-lab/01-dla-server/`). It runs the live model on camera frames. |
| FPGA AI Suite | Altera's toolkit for CoreDLA: compiler, runtime and example designs. Version 2025.3.1 here. |
| `graph.bin` | a compiled DLA graph: the output of `dla_compiler` |
| MMD | Memory-Mapped Device layer. The part of the CoreDLA runtime that talks to the hardware. We patched the HPS version (see NOT_INCLUDED.md). |
| OpenVINO IR | the model format that `dla_compiler` reads: `model.xml` (network) and `model.bin` (weights) |
| Yocto SDK | the cross-compile toolchain built with Yocto Poky. It builds the runtime and the server for the board. |

## OTA and the lab

| term | meaning |
|---|---|
| artifact | a Mender update package (`.mender` file). Our scripts write them to `build/`. |
| built-in model | a model the lab offers to everyone: fruit, flag and imagenet. Users cannot upload a model with one of these names. |
| catalog | the list of models the backend offers. `catalog.py` reads it from the `build/coredla-model-*.mender` files. |
| `coredla-model` | Mender update module for a classifier. One artifact holds the bitstream, overlay, `graph.bin`, `categories.txt`, the `.arch` and the model name. |
| `coredla-runtime` | Mender update module for the on-board inference stack, unpacked to `/opt/dla` |
| deployment | one Mender rollout of an artifact to the board |
| device ID | the board's ID on the Mender server. It goes in `lab-backend.env` as `DEVICE_ID`. |
| `fpga-reconfig` | Mender update module for a student bitstream. It reprograms the FPGA live, without a reboot. |
| `lab.env` | shared, non-secret settings for the host scripts, at the repository root |
| `lab-backend.env` | the backend's secrets: Mender URL, account, password and device ID. Never committed. |
| live model | the classifier that runs on the board now |
| Mender | the open-source OTA update system the lab uses. It has a server on the lab PC and a client on the board. |
| restore artifact | an `fpga-reconfig` artifact that holds only a `restore` file. The board puts its idle design back when it gets it. |
| session | one student's turn on the board, managed by the backend queue |
| Tailscale | a VPN that connects the board to the Mender server. MagicDNS gives the hosts stable names. |
| user model | a model a student uploaded through the web UI. It is marked by an `uploaded` file in its model folder. |

## Experiment IDs

The measurement scripts and data use **D** IDs (`run_D2.py`, `data/D2b-summary.md`). [2-07-measurement-results-reference](guides/2-remote-lab/2-07-measurement-results-reference.md) uses **E** IDs (E1 to E14) for the reported results. The [07-evidence README](../2-remote-lab/07-evidence/README.md) lists each D ID with its script.
