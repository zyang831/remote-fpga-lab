# 02-models: classifier models

One folder per model. Each holds a ResNet-18 network in OpenVINO IR form.

| folder | model name | classes |
|---|---|---|
| `fruit-v1/` | fruit | 15 |
| `flag/` | flag | 31 |

## Files in a model folder

| file | in the repository | what it is |
|---|---|---|
| `model.xml`, `model.bin` | yes | the network and its weights (OpenVINO IR) |
| `categories.txt` | yes | one class name per line |
| `name` | yes | the model name the lab uses. It can differ from the folder name. |
| `cpu_reference.json` | yes | CPU results used by the board-vs-CPU checks |
| `graph.bin` | no | compiled DLA graph. Build it with `2-remote-lab/03-training/compile.sh <folder>`. |
| `*.arch` | no | DLA architecture file. `compile.sh` copies it from `$DLA_ARCH`. |

## Make a Mender artifact

```bash
2-remote-lab/03-training/compile.sh fruit-v1
2-remote-lab/05-ota-artifacts/build-model.sh fruit-v1
```

The second command writes `build/coredla-model-fruit-<ver>.mender`. The lab backend lists every model it finds in `build/`.

Models that students upload through the web UI also land here, in a folder with an `uploaded` marker file.
