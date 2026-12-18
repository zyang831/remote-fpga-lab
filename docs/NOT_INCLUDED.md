# Files not in this repository

Our work used these files, but this repository does not contain them. You rebuild each one with your own licensed tools.

## Why they are missing

Most are derivatives of Altera FPGA AI Suite or Quartus IP, or of Terasic material. The Altera FPGA AI Suite licence allows distribution of FPGA images and runtime derivatives only inside licensed products under an end-user licence (Altera licence s.3 and s.4). A public repository is not such a product. The SD image is also too large to publish.

## How to use the hashes

After you rebuild a file, you can compare its sha256 with the table. Tool runs do not always give bit-identical output, so a different hash is not an error. To find out if your build works, use the [Part 1 checks](REPLICATION.md#part-1-checks).

## Files

"Put it at" is where the scripts look for the file. The `$NAME` paths come from [`lab.env`](../lab.env) at the repository root. You can change them there.

| file (name in the experiments) | put it at | size B | sha256 | what it is | rebuild with |
|---|---|---|---|---|---|
| `1-bitstream/led-bouncing.core.rbf` | `$BITSTREAM_DIR/led-bouncing.core.rbf` | 1687552 | 96e2d06e2890fffb2e649649cadc7d5560552225283959cde0dc5066a97bca4f | student demo design (D2/D3 bitstream series) | your own design for the board |
| `1-bitstream/led-johnson.core.rbf` | `$BITSTREAM_DIR/led-johnson.core.rbf` | 1679360 | fe5d6d9e698238c27f7643c4bcaa6798a2612f64c5349160032070d421e52e65 | student demo design | your own design for the board |
| `1-bitstream/ghrd.core.rbf` | `$BITSTREAM_DIR/ghrd.core.rbf` | 1576960 | 0415d069a907a36ce70c21b33f111004e9fe627aa35d2c77fb0bc8f76d1447d0 | Terasic GHRD-derived design | compile the unmodified Terasic GHRD with Quartus 25.3.1 as in [1-01](guides/1-coredla-bringup/1-01-fabric-coredla-runbook.md) Phase 1, without the DLA (steps 2, 14, 19, 22). Our rebuild is bit-identical. The resource package's prebuilt `output_file.core.rbf` does not load on a board booted with a 25.3.1 design. |
| `1-bitstream/edge-ai-dla.core.rbf` | `$BITSTREAM_DIR/edge-ai-dla.core.rbf`, and a copy at `$DLA_RBF` (`dla_small_sb20480.core.rbf`) | 3747840 | f1e4ab4d29fd4a41ccad5dcaceeedd149cebed397127b5be3cb8341c9fa46cde | CoreDLA design `AGX5_Small_k16c16_sb20480` with camera. The board's idle and boot design. | [1-01](guides/1-coredla-bringup/1-01-fabric-coredla-runbook.md) Phase 1 plus the camera scripts in `1-coredla-bringup/01-hardware/` |
| `CoreDLA_NoSoftmax/output_design.core.rbf` | `$BITSTREAM_DIR/CoreDLA_NoSoftmax/output_design.core.rbf` | 3284992 | 929cf663a8dc1b9b31001f4cae8d3f0f733d015cba0edf19803d24ee2aa9ed16 | CoreDLA variant without softmax | [1-01](guides/1-coredla-bringup/1-01-fabric-coredla-runbook.md) Phase 1 |
| `CoreDLA_Softmax/output_design.core.rbf` | `$BITSTREAM_DIR/CoreDLA_Softmax/output_design.core.rbf` | 3403776 | 97384bc0baff8ce90326cab1184f49b99bf4002b871829d90a2be29f30fdf282 | CoreDLA variant with softmax | [1-01](guides/1-coredla-bringup/1-01-fabric-coredla-runbook.md) Phase 1 |
| `2-remote-lab/04-board-services/dla_sb12883.core.rbf` | not used by the scripts in this repository | 3764224 | ce45df7113aed70d0b4d0d4bcdb4feacc809ad34369294d553c40242fa71ddeb | CoreDLA variant with stream buffer 12883 | [1-01](guides/1-coredla-bringup/1-01-fabric-coredla-runbook.md) Phase 1 |
| `fruit-v1/graph.bin` | `2-remote-lab/02-models/fruit-v1/graph.bin` | 67231231 | fa07ff382b2b91661a86aa81e93135e8f6b964711ab66de14d93c423c61b4c26 | compiled DLA graph (`dla_compiler` output) for the fruit model, for arch `AGX5_Small_k16c16_sb20480` | `2-remote-lab/03-training/compile.sh fruit-v1`. With `DLA_ARCH` at the Part 1 `AGX5_Small_NoSoftmax.arch` the size and hash differ (67304186 B); that is expected. |
| `flag/graph.bin` | `2-remote-lab/02-models/flag/graph.bin` | 67280448 | eb29566bd212e467ee45c9e84a77eb2a92901bfb9fb93b5eeda2a69ddad5747d | compiled DLA graph (`dla_compiler` output) for the flag model, for arch `AGX5_Small_k16c16_sb20480` | `2-remote-lab/03-training/compile.sh flag`. With the Part 1 `AGX5_Small_NoSoftmax.arch`: 67353403 B. |
| `fruit-v1/AGX5_Small_k16c16_sb20480.arch` | `$DLA_ARCH` | 2046 | eaee702fbd4e8168bfb42a16248d88aba5f5eedbf6f38f818713b1deecf330ea | DLA architecture file: k16 c16, stream buffer 20480. Custom, not one of the AI Suite 2025.3.1 example architectures. Used by the Part 2 camera design. | comes with the CoreDLA reference design for the DE25-Nano, see [2-07](guides/2-remote-lab/2-07-measurement-results-reference.md) section 2.3 |
| `runtime/libcoreDlaRuntimePlugin.so` | under `$DLA_RUNTIME` | 16782976 | 69fc303ad4c858ea4983d3994a8c18b100a9a27bffbd4df95ece27a0ae11174c | CoreDLA runtime plugin (HPS build) | [1-02b](guides/1-coredla-bringup/1-02b-runtime-build.md) |
| `runtime/libcoreDLAHeteroPlugin.so` | under `$DLA_RUNTIME` | 14106160 | b7f4d59a0035f84e34dede49618a676f341ea3a16d88920a64e29c4823b4e1f5 | CoreDLA hetero plugin | [1-02b](guides/1-coredla-bringup/1-02b-runtime-build.md) |
| `runtime/libhps_platform_mmd.so` | under `$DLA_RUNTIME` | 745648 | 329a215bf7dbf04b48959d7b3e2e78647efdb4e40867ecb6004971efca24ecb7 | HPS MMD, with our patch | [1-02b](guides/1-coredla-bringup/1-02b-runtime-build.md), patch in [1-01](guides/1-coredla-bringup/1-01-fabric-coredla-runbook.md) Phase 3 |
| `CoreDLA_GHRD/sdcard.img` | written to the microSD card | 5767168000 | 17ac98f9d7aeeb1adcf76fec123f7f8d37f43970a5671f4c8085c4e93d75e026 | base SD image: Ubuntu 22.04 rootfs (no Yocto) and kernel 6.12.11 | [1-03a](guides/1-coredla-bringup/1-03a-sdcard-image-guide.md) |

`compile.sh` copies `$DLA_ARCH` into the model folder, so each model folder ends up with one `.arch` file. `build-model.sh` reads it from there.

## Other things you get yourself

These are not ours to redistribute:

- Quartus Prime Pro 25.3.1 and Altera FPGA AI Suite 2025.3.1: vendor downloads, licence required.
- Terasic DE25-Nano resource package and GHRD: from the Terasic site.
- Linux socfpga, U-Boot and ATF sources: public upstream. The guides give the versions.
- Mender server source (github.com/mendersoftware/mender-server) and the Mender client 5.1.0.
- The Fruits dataset for the fruit model: see [`2-remote-lab/03-training/README.md`](../2-remote-lab/03-training/README.md).
