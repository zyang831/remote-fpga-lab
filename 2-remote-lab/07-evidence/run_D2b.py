"""D2b: run_D2.py with random 0-5 s inter-run gaps (seed 1), data in data/D2b-*/ (or SERIES-*).
python3 run_D2b.py model N | bit N   (the series the paper reports)."""
import os, runpy
os.environ.setdefault("GAP", "random"); os.environ.setdefault("SERIES", "D2b")
runpy.run_path(os.path.join(os.path.dirname(os.path.abspath(__file__)), "run_D2.py"), run_name="__main__")
