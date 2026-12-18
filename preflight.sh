#!/bin/bash
# Read-only prerequisite check before an agent (or you) runs docs/REPLICATION.md.
#   ./preflight.sh [--part1]
# Prints PASS / FAIL / MANUAL / TODO per item. FAIL = missing prerequisite the agent cannot create.
# TODO = file the setup itself builds; not a failure. Exit 1 if any FAIL. --part1 skips Part 2 items.
# Never writes, never uses sudo, never prints secret values.
set -u
cd "$(dirname "$0")"
REPO_ROOT=$PWD
. ./lab.env

PART2=1; [ "${1:-}" = "--part1" ] && PART2=0
fails=0; manuals=0

pass()   { printf 'PASS    %s\n' "$1"; }
fail()   { printf 'FAIL    %s\n        fix: %s\n' "$1" "$2"; fails=$((fails + 1)); }
manual() { printf 'MANUAL  %s\n        ask the user: %s\n' "$1" "$2"; manuals=$((manuals + 1)); }
todo()   { printf 'TODO    %s (built during setup)\n        how: %s\n' "$1" "$2"; }
need()   { command -v "$1" >/dev/null 2>&1 && pass "$1 ($("$1" --version 2>&1 | head -1))" || fail "$1 not found" "$2"; }

echo "== host"
[ "$(uname -s)" = Linux ] && pass "OS $(uname -sr)" || fail "not Linux" "use the Ubuntu 24.04 lab PC (docs/REPLICATION.md, What you need)"
free_gb=$(df -BG --output=avail "$REPO_ROOT" | tail -1 | tr -dc 0-9)
[ "$free_gb" -ge 200 ] && pass "free disk ${free_gb} GB" || fail "free disk ${free_gb} GB (< 200)" "Yocto SDK and Quartus builds need about 200 GB"
ram_gb=$(awk '/MemTotal/ {print int($2/1048576)}' /proc/meminfo)
[ "$ram_gb" -ge 32 ] && pass "RAM ${ram_gb} GB" || fail "RAM ${ram_gb} GB (< 32)" "Yocto builds need 32 GB or more (reference PC: 62 GB)"
need git "install git"
command -v ssh >/dev/null && pass "ssh ($(ssh -V 2>&1))" || fail "ssh not found" "install openssh-client"
need curl "install curl"
need docker "install Docker (Mender server, docs/guides/2-remote-lab/2-05-mender-ota-tailscale.md Part 1)"
need tailscale "install Tailscale (2-05 Part 3)"
command -v mender-artifact >/dev/null && pass "mender-artifact" || fail "mender-artifact not found" "install it from the Mender downloads page (OTA scripts package artifacts with it)"
command -v python3.12 >/dev/null && pass "python3.12" || fail "python3.12 not found" "install Python 3.12"

echo "== licensed tools (docs/NOT_INCLUDED.md, Other things you get yourself)"
[ -d "$AI_SUITE_ROOT" ] && pass "AI_SUITE_ROOT $AI_SUITE_ROOT" || fail "AI_SUITE_ROOT missing: $AI_SUITE_ROOT" "install Altera FPGA AI Suite 2025.3.1, or set AI_SUITE_ROOT"
[ -d "$OPENVINO_ROOT" ] && pass "OPENVINO_ROOT $OPENVINO_ROOT" || fail "OPENVINO_ROOT missing: $OPENVINO_ROOT" "install OpenVINO 2024.6 from the AI Suite, or set OPENVINO_ROOT"
if command -v quartus_sh >/dev/null; then
  q=$(quartus_sh --version 2>&1 | grep -m1 -o 'Version [0-9.]*')
  case "$q" in *25.3.1*) pass "Quartus $q" ;; *) fail "Quartus ${q:-unknown version}" "need Quartus Prime Pro 25.3.1" ;; esac
else
  fail "quartus_sh not on PATH" "install Quartus Prime Pro 25.3.1 and add its bin dir to PATH"
fi
manual "Quartus and AI Suite licences are valid" "confirm the licence file or server works (a compile starts without a licence error)"
manual "Terasic DE25-Nano resource package and GHRD downloaded" "give the agent the folder path"

echo "== repo"
for f in "$DLA_RBF" "$DLA_ARCH"; do
  [ -f "$f" ] && pass "present: ${f#"$REPO_ROOT"/}" || todo "$f" "for Part 1 point DLA_RBF/DLA_ARCH in lab.env at your step 1 build (golden_top.core.rbf, AGX5_Small_NoSoftmax.arch); else docs/NOT_INCLUDED.md"
done
[ -d "$DLA_RUNTIME" ] && pass "DLA_RUNTIME $DLA_RUNTIME" || todo "DLA_RUNTIME $DLA_RUNTIME" "docs/guides/1-coredla-bringup/1-02b-runtime-build.md"
[ -x "$OPENVINO_PY" ] && pass "OPENVINO_PY" || todo "OPENVINO_PY $OPENVINO_PY" "made in 1-01 Phase 3 step 13 (openvino-dev venv), or set OPENVINO_PY in lab.env"
bad=$(for s in $(git ls-files '*.sh'); do bash -n "$s" 2>&1 >/dev/null || echo "$s"; done)
[ -z "$bad" ] && pass "bash -n on every tracked .sh" || fail "syntax error in: $bad" "fix the script before running it"

echo "== non-published files (hash differences are a warning, not a failure)"
# Rows of docs/NOT_INCLUDED.md: | name | put it at | size | sha256 | ...
while IFS='|' read -r _ name dest _ sha _; do
  name=$(echo "$name" | tr -d '` '); dest=$(echo "$dest" | tr -d '`'); sha=$(echo "$sha" | tr -d ' ')
  case "$dest" in *'$BITSTREAM_DIR/'*) ;; *) continue ;; esac   # board files below are Part 1 outputs
  p=$(echo "$dest" | sed -E 's/^ *(\$BITSTREAM_DIR\/[^ ,]*).*/\1/; s#\$BITSTREAM_DIR#'"$BITSTREAM_DIR"'#')
  if [ ! -f "$p" ]; then
    [ "$PART2" = 1 ] && todo "$name at $p" "docs/NOT_INCLUDED.md"
  elif [ "$(sha256sum "$p" | cut -d' ' -f1)" = "$sha" ]; then pass "$name (hash matches)"
  else pass "$name (present; hash differs from ours, not an error)"
  fi
done < <(grep '^| `' docs/NOT_INCLUDED.md)

echo "== board"
if ssh -o BatchMode=yes -o ConnectTimeout=5 "$BOARD_SSH" true 2>/dev/null; then
  pass "ssh $BOARD_SSH (key auth)"
  st=$(ssh -o BatchMode=yes -o ConnectTimeout=5 "$BOARD_SSH" 'systemctl is-active dla-server' 2>/dev/null)
  pass "dla-server: ${st:-unknown}"
else
  manual "board reachable at $BOARD_SSH with key auth" "not reachable. Expected before the SD image is flashed. After flashing: connect network, ssh-copy-id, or fix BOARD_SSH in lab.env"
fi
ls /dev/ttyUSB* >/dev/null 2>&1 && pass "serial device present" || manual "serial console" "plug in the board USB-UART and add the user to the dialout group (docs/guides/0-setup/0-4-board.md)"
# a cable is a numbered line ("1) USB-BlasterIII [1-3]"); "1) Remote server ..." is not one
command -v jtagconfig >/dev/null && jtagconfig 2>/dev/null | grep -E '^ *[0-9]+\) ' | grep -vq 'Remote server' && pass "JTAG cable seen" || manual "USB-Blaster/JTAG visible" "connect the cable and check udev rules"

echo "== secrets (values are never printed)"
envf=2-remote-lab/06-backend/lab-backend.env
if [ -f "$envf" ]; then
  [ "$(stat -c %a "$envf")" = 600 ] && pass "$envf mode 600" || fail "$envf mode $(stat -c %a "$envf")" "chmod 600 $envf"
  for k in MENDER_URL MENDER_USER MENDER_PASS DEVICE_ID; do
    v=$(grep -m1 "^$k=" "$envf" | cut -d= -f2-)
    case "$v" in ''|'<'*) fail "$k empty or still a placeholder" "fill it in $envf" ;; *) pass "$k set" ;; esac
  done
else
  [ "$PART2" = 1 ] && todo "$envf" "copy lab-backend.env.example and fill it in once the Mender server exists"
fi

echo "== permissions"
sudo -n true 2>/dev/null && pass "passwordless sudo on this PC" || manual "sudo on this PC" "needed only for 'tc' (run_D8.py stall) and installs. Agent must ask before any sudo"
[ -n "${BOARD_SUDO:-}" ] && pass "BOARD_SUDO set" || manual "BOARD_SUDO (board sudo password)" "export it in the shell that starts the agent; never write it to a file"
manual "agent tool permissions" "allow Bash for: ssh, scp, git, docker, python, pip, quartus_*, bash on repo scripts. Keep SD-card writes, sudo, and live deploys on 'ask'"

if [ "$PART2" = 1 ]; then
  echo "== network (Part 2)"
  tailscale status >/dev/null 2>&1 && pass "tailscale logged in" || manual "Tailscale login" "run 'tailscale up' yourself (2-05 Part 3)"
  murl=$(grep -m1 '^MENDER_URL=' "$envf" 2>/dev/null | cut -d= -f2-)
  case "$murl" in http*) curl -ksf -m 5 -o /dev/null "$murl" && pass "Mender server reachable" || fail "Mender server not reachable at $murl" "start it (2-05 Part 1) and check the URL" ;; esac
fi

echo
echo "$fails FAIL, $manuals MANUAL"
[ "$fails" -eq 0 ]
