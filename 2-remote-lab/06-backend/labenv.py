"""Find the repo checkout and load its lab.env (shared, non-secret settings).

Host-side code locates files from REPO_ROOT, so moving the checkout or renaming a
folder is one change here instead of one per script. A variable already in the
environment wins over lab.env. Self-check: python labenv.py
"""

import os
import re
from pathlib import Path

REPO_ROOT = Path(os.environ.get("REPO_ROOT") or Path(__file__).resolve().parents[2])

# lab.env lines look like KEY=${KEY:-default} so the shell can source the same file.
_LINE = re.compile(r"(\w+)=\$\{\1:-(.*)\}")


def load(path: Path = REPO_ROOT / "lab.env") -> None:
    os.environ.setdefault("REPO_ROOT", str(REPO_ROOT))
    for line in path.read_text().splitlines():
        m = _LINE.fullmatch(line.strip())
        if m:
            os.environ.setdefault(m[1], os.path.expandvars(m[2]))


load()


if __name__ == "__main__":
    import tempfile

    with tempfile.TemporaryDirectory() as d:
        f = Path(d) / "lab.env"
        f.write_text("# c\nT_A=${T_A:-x}\nT_B=${T_B:-$REPO_ROOT/b}\nT_C=${T_C:-y}\nT_D=${T_E:-mismatch}\n")
        os.environ["T_C"] = "set"
        load(f)
    assert os.environ["T_A"] == "x", os.environ["T_A"]
    assert os.environ["T_B"] == f"{REPO_ROOT}/b", os.environ["T_B"]
    assert os.environ["T_C"] == "set"  # environment wins
    assert "T_D" not in os.environ  # malformed line ignored
    assert (REPO_ROOT / "2-remote-lab" / "06-backend" / "labenv.py").exists()
    print("ok: labenv")
