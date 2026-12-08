"""D15: own-model upload to live (method of MEASURE_VI.md line 6), random 0-5 s gap (seed 1).
python3 run_D15.py N   (N excludes the 1 warm-up). Rows -> data/D15-ownmodel/runs.csv. Time = POST upload until /session/model reports the new name."""
import sys, time, random, harness as h
d = f"{h.MODELS}/fruit-v1"; n = int(sys.argv[1]); env = open(f"{h.DATA}/env.md").readline().strip()
random.seed(1); lab = h.Lab(); made = []
with h.Series("D15-ownmodel", env) as s:
    s.cleanup(lab.finish)
    def delete_models():
        lab.switch("fruit")  # a model on the board cannot be deleted
        for m in made: lab.delete(m)
    s.cleanup(delete_models)
    for i in range(n + 1):
        lab.fresh(240); name = f"d15-{int(time.time()) % 100000}"; made.append(name)
        run = lambda: lab.upload(d, name)
        print(i, name, s.timed(name, run, warmup=(i == 0)), flush=True)
        g = random.uniform(0, 5); print(f"gap {g:.2f}", flush=True); time.sleep(g)
    print(s.summary())
