# 01-hardware: fabric design scripts

Tcl scripts that add our blocks to the Terasic GHRD in Platform Designer, and two small custom IP cores. The GHRD itself is not here: get it from the Terasic DE25-Nano resource package. [1-01-fabric-coredla-runbook](../../docs/guides/1-coredla-bringup/1-01-fabric-coredla-runbook.md) Phase 1 says when to run each script.

| file | what it does | needed for |
|---|---|---|
| `scripts/add_coredla_msgdma.tcl` | adds the mSGDMA that the CoreDLA HPS MMD needs | Part 1 |
| `scripts/add_camera_frontend.tcl` | adds the camera front end (MIPI D-PHY, CSI-2 RX, sensor I2C master) | Part 2 camera design |
| `scripts/add_camera_capture_msgdma.tcl` | adds a plain mSGDMA capture path in place of the VVP ISP, which is eval-only | Part 2 camera design |
| `scripts/add_camera_exports.tcl` | exports the camera pins to the top level | Part 2 camera design |
| `scripts/fix_camera_capture_wiring.tcl` | fixes four wiring problems found after the first `qsys-generate` of the capture path | Part 2 camera design |
| `custom_ip/cam_axi4s_tuser_strip/` | frame-aligned gate between `csi2_rx` and the capture mSGDMA. The name is historical: it began as a `tuser` strip. | Part 2 camera design |
| `custom_ip/debounce/` | debounce module from Altera (MIT-0) | GHRD |
