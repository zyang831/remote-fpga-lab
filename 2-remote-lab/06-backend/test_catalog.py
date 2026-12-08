"""Model catalog self-check. Run: python test_catalog.py

No hardware, no Mender: the catalog is read from files, so each test builds a
throwaway BUILD_DIR / MODELS_DIR.
"""

import os
import tempfile
import time
from pathlib import Path

os.environ.setdefault("MENDER_URL", "http://fake")
os.environ.setdefault("MENDER_USER", "fake")
os.environ.setdefault("MENDER_PASS", "fake")
os.environ.setdefault("DEVICE_ID", "fake-device")

import catalog
import config


def fresh(builtin=("fruit", "flag"), pins=None):
    root = Path(tempfile.mkdtemp())
    config.BUILD_DIR, config.MODELS_DIR = root / "build", root / "models"
    config.BUILD_DIR.mkdir()
    config.MODELS_DIR.mkdir()
    config.BUILTIN_MODELS, config.MODEL_PINS = tuple(builtin), dict(pins or {})


def built(artifact, age=0.0):
    """A .mender as build-model.sh leaves it; age pushes its mtime into the past."""
    f = config.BUILD_DIR / f"{artifact}.mender"
    f.write_bytes(b"x")
    t = time.time() - age
    os.utime(f, (t, t))


def test_builtins_come_from_build_dir_newest_wins():
    fresh()
    built("coredla-model-flag-11111111", age=20)
    built("coredla-model-flag-22222222", age=10)
    built("coredla-model-fruit-33333333")
    built("coredla-model-badgraph-1-44444444")  # neither built-in nor uploaded: not offered
    assert catalog.models() == {"fruit": "coredla-model-fruit-33333333", "flag": "coredla-model-flag-22222222"}
    assert catalog.artifact("flag") == "coredla-model-flag-22222222"
    assert catalog.artifact("badgraph-1") is None


def test_pin_supplies_a_builtin_missing_from_build_dir():
    fresh(pins={"fruit": "coredla-model-fruit-7580298c", "flag": "coredla-model-flag-73107bc0"})
    built("coredla-model-flag-99999999")
    # a pin is explicit: it wins over a local build of the same name
    assert catalog.models() == {"fruit": "coredla-model-fruit-7580298c", "flag": "coredla-model-flag-73107bc0"}


def test_default_is_first_available_builtin():
    fresh(builtin=("fruit", "flag", "imagenet"))
    assert catalog.default() == "fruit"  # nothing built yet: still the configured first
    built("coredla-model-flag-22222222")
    assert catalog.default() == "flag"
    assert catalog.is_builtin("imagenet") and not catalog.is_builtin("mine")


def test_user_upload_listed_after_builtins_and_survives_restart():
    fresh()
    built("coredla-model-fruit-33333333")
    d = config.MODELS_DIR / "mine"
    d.mkdir()
    catalog.mark_uploaded(d)
    assert catalog.artifact("mine") is None  # uploaded but not built yet: not offered
    built("coredla-model-mine-deadbeef")
    # nothing in memory: a backend restart reads the same answer from disk
    assert list(catalog.models().items()) == [("fruit", "coredla-model-fruit-33333333"), ("mine", "coredla-model-mine-deadbeef")]


def test_remove_deletes_user_model_files_only():
    fresh()
    built("coredla-model-fruit-33333333")
    d = config.MODELS_DIR / "mine"
    d.mkdir()
    catalog.mark_uploaded(d)
    built("coredla-model-mine-11111111", age=10)
    built("coredla-model-mine-deadbeef")
    assert catalog.remove("fruit") is None and catalog.artifact("fruit")  # built-ins stay
    assert catalog.remove("mine") == "coredla-model-mine-deadbeef"
    assert not d.exists() and not list(config.BUILD_DIR.glob("coredla-model-mine-*"))
    assert catalog.remove("mine") is None


def test_remove_spares_a_model_whose_name_extends_it():
    fresh()
    for n in ("foo", "foo-bar"):
        catalog.mark_uploaded((config.MODELS_DIR / n).mkdir() or config.MODELS_DIR / n)
    built("coredla-model-foo-11111111")
    built("coredla-model-foo-bar-22222222")
    assert catalog.remove("foo") == "coredla-model-foo-11111111"
    assert catalog.artifact("foo-bar") == "coredla-model-foo-bar-22222222"


def test_default_is_never_a_user_model():
    fresh()
    d = config.MODELS_DIR / "mine"
    d.mkdir()
    catalog.mark_uploaded(d)
    built("coredla-model-mine-deadbeef")  # the only thing built
    assert catalog.default() == "fruit"


if __name__ == "__main__":
    for name, fn in list(globals().items()):
        if name.startswith("test_"):
            fn()
            print("ok:", name)
