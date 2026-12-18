# Archive

Design plans, research notes, test plans and a development log from building the lab. The replication does not need them. They stay because [`../guides/2-remote-lab/2-07-measurement-results-reference.md`](../guides/2-remote-lab/2-07-measurement-results-reference.md) cites several as original evidence.

| file | what it is |
|---|---|
| `CAMERA_MIGRATION_PLAN.md` | plan for moving the demo to the live IMX519 camera |
| `DEMO_DIAGRAMS.md` | diagrams of the demo design |
| `DEMO_OPTIMIZATION_PLAN.md` | latency and accuracy tuning notes (evidence for paper figures) |
| `DEMO_STRESS_TEST_PLAN.md` | stress-test plan and results (model-switch loop, load) |
| `EDGE_AI_DEMO_PLAN.md`, `EDGE_AI_DEMO_RESEARCH.md` | first demo plan and the research behind it |
| `MENDER_FPGA_OTA_RESEARCH.md` | research on OTA for FPGA bitstreams |
| `MODEL_TRAINING_PLAN.md`, `MODEL_ROBUSTNESS_PLAN.md` | model training and robustness plans |
| `OTA_HARDENING_PLAN.md` | step-by-step OTA hardening log (watchdog, graph check) |
| `USB_WEBCAM_DWC2_FIFO.md` | dwc2 host FIFO kernel patch investigation |
| `RECORD_1-03b_SDCARD_BSP_BUILD.md` | how the first SD image was built, before the DLA fixes (superseded by guide 1-03a) |
| `RECORD_1-03c_SDCARD_IMAGE_CHANGES.md` | what changed between the first SD image and the one the board ran (folded into 1-03a) |
| `RECORD_2-04_BOARD_INFERENCE_BRINGUP.md` | the first inference bring-up on the board and the problems found (superseded by 1-01 and `04-board-services/`) |
| `COREDLA_RELEASE_README.md` | deploy-prebuilt-bundle path; the bundle is not published, see [`../NOT_INCLUDED.md`](../NOT_INCLUDED.md) |

Folder paths in these files are as of the time they were written (`backend/`, `models/`, `board/`...). Current names: see the root [README](../../README.md).
