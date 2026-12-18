# 07-evidence: measurements and their data

The scripts that produced our reported numbers, and our results in `data/`. Each experiment has a **D** ID. The ID appears in the script name and in the data folder name.

How to run them, and what to set up first, is in [REPLICATION.md](../../docs/REPLICATION.md#reproduce-the-measurements). How each reported number comes from this data is in [2-07-measurement-results-reference](../../docs/guides/2-remote-lab/2-07-measurement-results-reference.md), which uses **E** IDs for the reported results.

## Experiments

| ID | what it measures | script | our data |
|---|---|---|---|
| D1 | network round-trip time and throughput to the board | `net_probe.py` | `data/D1-net/` |
| D2 | model switch and bitstream programming time, 1 s gaps | `run_D2.py` | `data/D2-*` |
| D2b | the same with random 0-5 s gaps. This is the series used for the model-switch results (E2). | `run_D2b.py` | `data/D2b-*` |
| D3 | where the time goes in one switch, stage by stage | `run_D3.py`, `analyze_D3.py`, `stage_pilot.py` (one-run pilot) | `data/D3-*` |
| D4 | which bad uploads the backend rejects | `run_D4.py` | `data/D4-*` |
| D5 | board labels against CPU labels, flag and fruit | `analyze_flags.py` | `data/D5-*` |
| D6 | CPU-only and CoreDLA latency on the board | `run_D6.py`, `run_D6dla.py`, `bench_cpu.py`, `cpu_bench/`, `dla_bench/` | `data/D6-*` |
| D8 | recovery from failures: graph cut, release, stalled download | `run_D8.py` | `data/D8-*` |
| D9 | station cost | by hand | `data/D9-*` |
| D10 | video bandwidth per viewer | `run_D10.py` | `data/D10-*` |
| D12 | Mender server load with simulated devices | `run_D12.py` | `data/D12-*` |
| D14 | D2b over Wi-Fi | `run_D2b.py` with `SERIES=D14-wifi` | `data/D14-*` |
| D15 | own-model upload until the model is live | `run_D15.py` | `data/D15-*` |
| VI | bitstream and own-model upload times (E1, E3) | `measure_VI.py` | `data/MEASURE_VI.md` |

`data/env.md` records the software and hardware versions of the runs.

## Shared code

`harness.py` holds what the run scripts share: the `Lab` class that drives the backend, the board helpers and the CSV writer. `python3 harness.py env` and `python3 harness.py offset` record the environment and the board-PC clock offset. They need `python3` with `requests` (Ubuntu: `sudo apt install python3-requests`).

## Your own runs

`data/` holds our published results. The scripts write there by default, so a rerun overwrites them. Set `DATA_DIR` first; `harness.py`, every `run_*.py` and `analyze_flags.py` read it:

```bash
export DATA_DIR=~/lab-runs
python3 harness.py env          # writes $DATA_DIR/env.md, which the run scripts read
python3 run_D2b.py model 5      # writes $DATA_DIR/D2b-model/
```
