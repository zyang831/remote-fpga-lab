"""Model catalog: the classifiers a session can put on the board.

A model is a coredla-model Mender artifact that build-model.sh leaves in
BUILD_DIR as coredla-model-<name>-<ver>.mender. The catalog is read from those
files, so it holds no hand-typed hash and survives a backend restart:
  - built-ins: config.BUILTIN_MODELS, or a MODEL_PINS entry when the .mender
    is only on the Mender server
  - user uploads: MODELS_DIR/<name>/ carries an `uploaded` marker
Newest .mender per name wins. Self-check: python test_catalog.py
"""

import shutil
from pathlib import Path

import config

PREFIX = "coredla-model-"
UPLOADED = "uploaded"


def _name(mender: Path) -> str:
    """coredla-model-<name>-<ver>.mender -> <name> (names may contain '-', ver does not)."""
    return mender.stem[len(PREFIX):].rsplit("-", 1)[0]


def _built() -> dict[str, str]:
    """name -> newest artifact in BUILD_DIR."""
    found: dict[str, str] = {}
    for f in sorted(config.BUILD_DIR.glob(f"{PREFIX}*.mender"), key=lambda p: p.stat().st_mtime):
        found[_name(f)] = f.stem
    return found


def models() -> dict[str, str]:
    """name -> artifact, built-ins first in BUILTIN_MODELS order."""
    built = _built()
    pinned = {**built, **config.MODEL_PINS}  # a pin is explicit, it wins
    out = {n: pinned[n] for n in config.BUILTIN_MODELS if n in pinned}
    for n in sorted(built):
        if not is_builtin(n) and (config.MODELS_DIR / n / UPLOADED).is_file():
            out[n] = built[n]
    return out


def artifact(name: str) -> str | None:
    return models().get(name)


def default() -> str:
    """Model put back after a session: the first available built-in, else the configured first."""
    return next((n for n in models() if is_builtin(n)), config.BUILTIN_MODELS[0])


def is_builtin(name: str) -> bool:
    return name in config.BUILTIN_MODELS


def mark_uploaded(model_dir: Path) -> None:
    """Mark a MODELS_DIR/<name>/ written by the upload route as a user model."""
    (model_dir / UPLOADED).write_text("")


def remove(name: str) -> str | None:
    """Delete a user model's IR and every .mender built from it. Returns the artifact
    that was live in the catalog (for the caller to drop from Mender), None if not a user model."""
    art = artifact(name)
    if art is None or is_builtin(name):
        return None
    shutil.rmtree(config.MODELS_DIR / name, ignore_errors=True)
    for f in config.BUILD_DIR.glob(f"{PREFIX}{name}-*.mender"):
        if _name(f) == name:  # the glob also matches <name>-other-<ver>
            f.unlink(missing_ok=True)
    return art
