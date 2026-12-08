# Documentation

Start with [REPLICATION.md](REPLICATION.md): build order, pass/fail checks, measurement scripts. Open a guide only when a step there names it. Guide numbers follow the REPLICATION.md steps (the "RUNBOOK" in REPLICATION.md is guide 01).

## Part 1 guides (`guides/`, in build order)
| no. | guide | task | REPLICATION step |
|---|---|---|---|
| 01 | [01-fabric-coredla-runbook](guides/01-fabric-coredla-runbook.md) | build the CoreDLA fabric design, run `dla_benchmark` | 1 |
| 02a | [02a-sdcard-image-guide](guides/02a-sdcard-image-guide.md) | build and flash the SD image (start here for step 2) | 2 |
| 02b | [02b-sdcard-bsp-build](guides/02b-sdcard-bsp-build.md) | build the HPS Linux BSP | 2 |
| 02c | [02c-sdcard-image-changes](guides/02c-sdcard-image-changes.md) | changes made after the first image | 2 |
| 03a | [03a-runtime-build](guides/03a-runtime-build.md) | cross-build the CoreDLA runtime | 3 |
| 03b | [03b-yocto-sdk-build](guides/03b-yocto-sdk-build.md) | build the Yocto SDK used by 03a and the benchmarks | 3 |
| 04 | [04-board-inference-services](guides/04-board-inference-services.md) | run inference, install board services | 4, 5 |
| 05 | [05-board-network-wifi](guides/05-board-network-wifi.md) | USB Wi-Fi dongle bring-up | Board network |
| 06 | [06-mender-ota-tailscale](guides/06-mender-ota-tailscale.md) | Mender server, client and Tailscale | 6 |

## Reference
| file | content |
|---|---|
| [NOT_INCLUDED.md](NOT_INCLUDED.md) | files not in the repository, with sha256 and rebuild path |
| [07-paper-results-reference](guides/07-paper-results-reference.md) | how each paper number was obtained and how to reproduce it (Part 2) |
| [../2-remote-lab/07-evidence/data/env.md](../2-remote-lab/07-evidence/data/env.md) | measured software and hardware versions |

## Archive
[archive/](archive/README.md): design plans and research notes. Not needed to replicate.
