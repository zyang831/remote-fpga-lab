import os
from pathlib import Path

import labenv

BASE_DIR = Path(__file__).parent
REPO_ROOT = labenv.REPO_ROOT
MODELS_DIR = REPO_ROOT / "2-remote-lab" / "02-models"
OTA_DIR = REPO_ROOT / "2-remote-lab" / "05-ota-artifacts"
BUILD_DIR = REPO_ROOT / "build"  # build-model.sh writes <artifact>.mender here

MENDER_URL = os.environ["MENDER_URL"]
MENDER_USER = os.environ["MENDER_USER"]
MENDER_PASS = os.environ["MENDER_PASS"]

# The board's Mender device id, from lab-backend.env. preflight() switches to the
# live board when this one stopped checking in (its Mender identity changed).
DEVICE_ID = os.environ["DEVICE_ID"]
DEVICE_TYPE = os.environ.get("DEVICE_TYPE", "de25-nano")

SESSION_SECONDS = int(os.environ.get("SESSION_SECONDS", 1200))
ACK_GRACE_SECONDS = int(os.environ.get("ACK_GRACE_SECONDS", 120))
MAX_RBF_BYTES = int(os.environ.get("MAX_RBF_BYTES", 8 * 1024 * 1024))
# Every Agilex 5 core.rbf built here (GHRD, DLA, golden, student uploads) starts with
# these bytes; random data sent to the board wedged its FPGA manager until a power
# cycle (docs/archive/OTA_HARDENING_PLAN.md step 4b). The smallest good one is 1.5 MB, a
# 64 KiB truncation programmed "ok". ponytail: header + size heuristic, not a format
# check; a crafted file still passes, the board-side stuck detector covers that.
RBF_MAGIC = bytes.fromhex("9548296250000000")
MIN_RBF_BYTES = 1024 * 1024

BOARD_STREAM_URL = os.environ["BOARD_STREAM_URL"]  # default in lab.env

DTB_PATH = BASE_DIR / "assets" / "my_overlay.dtb"
GHRD_RBF_PATH = BASE_DIR / "assets" / "ghrd.core.rbf"
UPLOADS_DIR = BASE_DIR / "uploads"
# ssh multiplexing socket: a Unix socket path must stay under ~108 bytes, so not under the repo (a deep checkout overflows it)
SSH_CONTROL_PATH = f"/tmp/fpga-lab-ssh-{os.getuid()}-%C"
# fpga-reconfig artifact whose payload is only a `restore` file: the board puts its
# idle (last good model) design back. Built once, see docs/archive/OTA_HARDENING_PLAN.md step 4.
RESTORE_ARTIFACT = os.environ.get("RESTORE_ARTIFACT", "fpga-restore-v1")
RELEASE_RETRIES = 10
RELEASE_RETRY_SECONDS = 30

# Phase 1 (edge AI demo): inference goes over ssh to the board's dla-server
# spool, never through Mender. Key auth as terasic, see docs/guides/0-setup/0-4-board.md section B.
BOARD_SSH = os.environ["BOARD_SSH"]  # default in lab.env
BOARD_SPOOL = os.environ.get("BOARD_SPOOL", "/var/lib/dla/spool")
BOARD_MODEL_DIR = os.environ.get("BOARD_MODEL_DIR", "/var/lib/dla/model")
# Phase 2: model catalog, read from BUILD_DIR by catalog.py. Built-in model names
# in order; the first available is the default, put back after a session that
# programmed its own .rbf over the DLA design. User uploads may not shadow these.
BUILTIN_MODELS = tuple(os.environ.get("BUILTIN_MODELS", "fruit,flag,imagenet").split(","))
# Optional pins for a built-in whose .mender is only on the Mender server, not in
# BUILD_DIR: MODEL_CATALOG="fruit=coredla-model-fruit-7580298c,flag=..."
MODEL_PINS = dict(kv.split("=", 1) for kv in os.environ.get("MODEL_CATALOG", "").split(",") if kv)

# Phase 3: user IR upload. Files land in MODELS_DIR/<name>/ and
# OTA_DIR/build-user-model.sh (CPU smoke + dla_compiler + bundle) runs there.
# Uploads must be the notebook kit's ResNet-18 (fine-tuned from fruit-v1), the same
# backbone as the catalog models (2026-09-28).
REFERENCE_IR_XML = MODELS_DIR / "fruit-v1" / "model.xml"
MAX_IR_XML_BYTES = int(os.environ.get("MAX_IR_XML_BYTES", 1024 * 1024))
MAX_IR_BIN_BYTES = int(os.environ.get("MAX_IR_BIN_BYTES", 128 * 1024 * 1024))
MAX_CATEGORIES_BYTES = int(os.environ.get("MAX_CATEGORIES_BYTES", 64 * 1024))
BUILD_TIMEOUT_SECONDS = float(os.environ.get("BUILD_TIMEOUT_SECONDS", 900))
