"""D2: python3 run_D2.py model N | bit N   (N excludes the 1 warm-up). Rows -> data/<SERIES>-*/runs.csv.
GAP=random (as run_D2b.py sets it): random 0-5 s inter-run gap, seed 1. SERIES names the data folder (default D2)."""
import os, sys, time, random, harness as h
R = h.BITSTREAMS  # withheld .rbf files, docs/NOT_INCLUDED.md
BITS = [f"{R}/{n}.core.rbf" for n in ("led-bouncing", "led-johnson", "ghrd", "edge-ai-dla")] + \
       [f"{R}/CoreDLA_NoSoftmax/output_design.core.rbf", f"{R}/CoreDLA_Softmax/output_design.core.rbf"]
mode, n = sys.argv[1], int(sys.argv[2]); env = open(f"{h.DATA}/env.md").readline().strip()
RANDOM_GAP = os.environ.get("GAP") == "random"


def gap():
    if not RANDOM_GAP: return time.sleep(1)
    g = random.uniform(0, 5); print(f"gap {g:.2f}", flush=True); time.sleep(g)


random.seed(1); lab = h.Lab()
with h.Series(f"{os.environ.get('SERIES', 'D2')}-{mode}", env) as s:
    s.cleanup(lab.finish)
    if mode == "model":
        names = ["flag", "fruit"]
        for i in range(n + 1):
            lab.fresh(150); tgt = names[i % 2]
            print(i, tgt, s.timed(tgt, lambda: lab.switch(tgt), warmup=(i == 0)), flush=True); gap()
    else:
        for i in range(n + 1):
            lab.fresh(120); f = BITS[i % len(BITS)]
            label = f.split("/")[-2] if "output_design" in f else f.split("/")[-1]
            print(i, label, s.timed(label, lambda: lab.program(f), sha256=h.sha(f), warmup=(i == 0)), flush=True); gap()
    print(s.summary())
