# Paper-version snapshot

This repository is a snapshot of two working repositories at the time of the paper. Their working trees had uncommitted changes then. So this repository is the snapshot itself, not a copy of the base commits.

| source repository | base commit | changes on top |
|---|---|---|
| lab-backend | `1cd01b95d6b701423260e9fbb00e22765f21a743` | 3 modified files: `main.py`, `model_upload.py`, `test_main.py` |
| edge-ai-demo | `2e809e8abd771ebc909612ca8f8f8c1070928eb7` | working-tree changes |

Left out of the snapshot:

- secrets (`lab-backend.env`)
- logs and uploads
- the 43 MB `fruit-v1.pt` weights

Private Tailscale host names were replaced by `mender.example.ts.net`.

## Old folder names

The repository was reorganised after the snapshot. Older notes, including everything in [`docs/archive/`](docs/archive/README.md), use the old names.

| old name | current name |
|---|---|
| `hardware/` | `1-coredla-bringup/01-hardware/` |
| `bringup/` | `1-coredla-bringup/02-sdcard-image/` |
| `dla-server/` | `2-remote-lab/01-dla-server/` |
| `models/` | `2-remote-lab/02-models/` |
| `training/`, `data/` | `2-remote-lab/03-training/` |
| `board/` | `2-remote-lab/04-board-services/` |
| `artifacts/` | `2-remote-lab/05-ota-artifacts/` |
| `backend/` | `2-remote-lab/06-backend/` |
| `evidence/` | `2-remote-lab/07-evidence/` |
| `docs/*.md` design notes | `docs/archive/` |
| `docs/` guides | `docs/guides/`, renamed as listed in [`docs/README.md`](docs/README.md) |
