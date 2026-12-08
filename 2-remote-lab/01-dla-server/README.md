# 01-dla-server: inference server

`dla-server` runs on the board. It loads the live model's `graph.bin`, runs it on the DLA, and serves the camera view with the top-5 labels.

## Build

`build.sh` cross-compiles it on the lab PC with the Yocto SDK and the runtime from [1-03a-runtime-build](../../docs/guides/1-coredla-bringup/1-03a-runtime-build.md). It reads `DLA_RUNTIME` and `AI_SUITE_ROOT` from [`lab.env`](../../lab.env).

```bash
2-remote-lab/01-dla-server/build.sh
```

## Install

Do not copy the binary by hand. `2-remote-lab/05-ota-artifacts/build-runtime.sh` packages it as a `coredla-runtime` artifact, and Mender installs it to `/opt/dla` on the board. The board starts it through `2-remote-lab/04-board-services/dla-server.sh`.
