# Documentation

Start with [REPLICATION.md](REPLICATION.md). It gives the build order and the checks. Open a guide below only when a REPLICATION step names it.

Guide names follow the repository. The first number is the part (1 or 2). The second number matches the repository folder that the guide works with.

## Part 1 guides: CoreDLA bring-up

| guide | what it does | REPLICATION step |
|---|---|---|
| [1-01-fabric-coredla-runbook](guides/1-coredla-bringup/1-01-fabric-coredla-runbook.md) | Builds the CoreDLA fabric design and runs `dla_benchmark` on the board. | 1, check 2 |
| [1-02a-sdcard-image-guide](guides/1-coredla-bringup/1-02a-sdcard-image-guide.md) | Builds and flashes the SD image. This is the complete guide for step 2. | 2 |
| [1-02b-sdcard-bsp-build](guides/1-coredla-bringup/1-02b-sdcard-bsp-build.md) | Records how the first BSP image was built, before the fixes. Reference only. | 2 |
| [1-02c-sdcard-image-changes](guides/1-coredla-bringup/1-02c-sdcard-image-changes.md) | Lists what changed between the first image and the final one. | 2 |
| [1-03b-yocto-sdk-build](guides/1-coredla-bringup/1-03b-yocto-sdk-build.md) | Builds the Yocto SDK (the cross-compile toolchain). Do this before 1-03a. | 3 |
| [1-03a-runtime-build](guides/1-coredla-bringup/1-03a-runtime-build.md) | Cross-builds the CoreDLA runtime and copies it to the board. | 3 |

## Part 2 guides: OTA and the remote lab

| guide | what it does | REPLICATION step |
|---|---|---|
| [2-04-board-inference-services](guides/2-remote-lab/2-04-board-inference-services.md) | Records the first inference bring-up and the problems found. Reference only: for step 5 use [`04-board-services/README.md`](../2-remote-lab/04-board-services/README.md). | 5 |
| [2-04b-board-network-wifi](guides/2-remote-lab/2-04b-board-network-wifi.md) | Brings up the USB Wi-Fi dongle. | Board network |
| [2-05-mender-ota-tailscale](guides/2-remote-lab/2-05-mender-ota-tailscale.md) | Sets up the Mender server, the Mender client and Tailscale. | 6 |
| [2-07-measurement-results-reference](guides/2-remote-lab/2-07-measurement-results-reference.md) | Explains how each reported number was obtained and how to reproduce it. | measurements |

## Reference

| file | content |
|---|---|
| [GLOSSARY.md](GLOSSARY.md) | terms and file types used in the guides |
| [NOT_INCLUDED.md](NOT_INCLUDED.md) | files not in the repository, with sha256, where to put them and how to rebuild them |
| [`lab.env`](../lab.env) | host paths and addresses that the scripts read |
| [`env.md`](../2-remote-lab/07-evidence/data/env.md) | measured software and hardware versions |
| [`07-evidence/README.md`](../2-remote-lab/07-evidence/README.md) | experiment IDs (D2 to D15) and their scripts |

## Archive

[archive/](archive/README.md) holds design plans and research notes. You do not need them to replicate the work. They use the folder names from before the reorganisation. [SNAPSHOT.md](../SNAPSHOT.md) maps the old names to the new ones.
