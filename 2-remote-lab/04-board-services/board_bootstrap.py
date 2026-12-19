#!/usr/bin/env python3
"""Give a fresh DE25-Nano a network and SSH, using only the USB-UART serial cable.

    BOARD_PASSWORD=... WIFI_PASSWORD=... ./board_bootstrap.py \
        --port /dev/ttyUSB0 --pkg ../../build/aicpkg.tgz --ssid MyWifi [--yes]

Steps (each asks first, unless --yes): log in, push the dongle driver package,
install it, join Wi-Fi, set the clock, install curl, install your SSH key.
It ends by printing the board's IP and the BOARD_SSH line for your shell.
Guide: docs/guides/0-setup/0-4-board.md. Standard library only.
"""
import argparse, base64, hashlib, os, re, select, subprocess, sys, time
from pathlib import Path


class Console:
    def __init__(self, path):
        subprocess.run(["stty", "-F", path, "115200", "raw", "-echo", "-ixon", "-ixoff"], check=True)
        self.fd = os.open(path, os.O_RDWR | os.O_NOCTTY)
        self.buf = self.before = ""

    def send(self, text):
        os.write(self.fd, text.encode())

    def expect(self, pattern, timeout=30):
        """Read until `pattern` matches the unread output. Returns the match."""
        end = time.time() + timeout
        while time.time() < end:
            if m := re.search(pattern, self.buf):
                self.before, self.buf = self.buf[:m.start()], self.buf[m.end():]
                return m
            if select.select([self.fd], [], [], 0.2)[0]:
                self.buf += os.read(self.fd, 4096).decode(errors="replace")
        raise TimeoutError(f"no match for {pattern!r}; last output: {self.buf[-200:]!r}")

    def run(self, cmd, timeout=30):
        """Run a shell command on the board. Returns (exit code, output)."""
        self.send(f'{cmd}; echo "@@$?@@"\n')
        # The echoed command line holds the literal "$?", so only the real marker has digits.
        m = self.expect(r"@@(\d+)@@", timeout)
        return int(m.group(1)), self.before

    def login(self, user, password):
        prompt = r"login: ?$|[Pp]assword: ?$|[$#] ?$"
        if not select.select([self.fd], [], [], 2)[0] and not self.buf:
            self.send("\n")             # silent console: nudge it. Otherwise a prompt is waiting; an Enter would queue a second
        for _ in range(8):
            m = self.expect(prompt, 15)
            if m.group(0).startswith("l") or "login" in m.group(0):
                self.send(user + "\n")
            elif "assword" in m.group(0):
                self.send(password + "\n")
            else:
                return
        raise RuntimeError("login did not reach a shell prompt")

    def push(self, data, dest):
        """Send bytes through the tty as base64 heredocs; verify with md5."""
        b64 = base64.b64encode(data).decode()
        self.run("stty -echo; : > /tmp/push.b64")
        for i in range(0, len(b64), 4096):          # 4 KB per write, 76-char lines (tty line limit is 4096)
            c = b64[i:i + 4096]
            lines = "\n".join(c[j:j + 76] for j in range(0, len(c), 76))
            self.send(f"cat >> /tmp/push.b64 <<'EOFX'\n{lines}\nEOFX\n")
            self.expect(r"[$#] ?$", 30)
        self.run("stty echo")
        _, out = self.run(f"base64 -d /tmp/push.b64 > {dest} && md5sum {dest}", 60)
        if hashlib.md5(data).hexdigest() not in out:
            raise RuntimeError(f"md5 mismatch for {dest}; expected {hashlib.md5(data).hexdigest()}")


def check(rc_out, what):
    rc, out = rc_out
    if rc != 0:
        raise RuntimeError(f"{what} failed (exit {rc}): {out.strip()[-200:]}")


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--port", required=True, help="serial device, e.g. /dev/ttyUSB0")
    ap.add_argument("--pkg", required=True, type=Path, help="aicpkg.tgz built on the lab PC")
    ap.add_argument("--ssid", required=True)
    ap.add_argument("--pubkey", type=Path, default=Path.home() / ".ssh/id_ed25519.pub")
    ap.add_argument("--yes", action="store_true", help="do not ask before each step")
    a = ap.parse_args(argv)
    user = os.environ.get("BOARD_USER", "terasic")
    pw, wifi_pw = os.environ.get("BOARD_PASSWORD"), os.environ.get("WIFI_PASSWORD")
    if not (pw and wifi_pw):
        sys.exit("set BOARD_PASSWORD and WIFI_PASSWORD in the environment (never as arguments)")

    def step(name):
        print(f"== {name}", flush=True)
        if not a.yes and input("   run it? [y/N] ").lower() != "y":
            sys.exit("stopped by user")

    c = Console(a.port)
    step("log in")
    c.login(user, pw)

    step("push the driver package (about 6 minutes per MB at 115200)")
    c.push(a.pkg.read_bytes(), "/tmp/aicpkg.tgz")

    def sudo_auth():
        c.send("sudo -k; sudo -S -v\n")
        c.expect(r"[Pp]assword.*: ?$", 10)
        c.send(pw + "\n")
        c.expect(r"[$#] ?$", 10)

    step("install the driver, switch the dongle to Wi-Fi mode (uses sudo)")
    sudo_auth()
    check(c.run('mkdir -p /tmp/aic && tar xzf /tmp/aicpkg.tgz -C /tmp/aic 2>/dev/null; cd /tmp/aic && '
                'K=$(uname -r); M=/lib/modules/$K/kernel/drivers/net/wireless/aic8800 && '
                'sudo mkdir -p $M /lib/firmware/aic8800D80 && sudo install -m 644 aic_load_fw.ko aic8800_fdrv.ko $M/ && '
                'sudo cp -r aic8800D80/* /lib/firmware/aic8800D80/ && sudo cp aic.rules /etc/udev/rules.d/ && '
                'sudo udevadm control --reload-rules && sudo depmod -a', 60), "driver install")
    c.run("sudo usb_modeswitch -v a69c -p 5723 -KQ; sleep 5", 30)   # no-op if already switched
    check(c.run("sudo modprobe aic8800_fdrv; sleep 8", 40), "modprobe aic8800_fdrv")
    _, out = c.run("echo IF=$(ip -br link | awk '/^wlx/{print $1; exit}')")
    if not (m := re.search(r"IF=(wlx\w+)", out)):
        sys.exit("no wlx interface after modprobe: is the dongle plugged in?")
    iface = m.group(1)

    step(f"join Wi-Fi '{a.ssid}' on {iface}")
    check(c.run(f'sudo nmcli device wifi connect "{a.ssid}" password "{wifi_pw}" ifname {iface}', 60), "nmcli connect")
    check(c.run("ping -c3 -W3 1.1.1.1", 20), "ping 1.1.1.1")

    step("set the clock and install curl")
    now = time.strftime("%Y-%m-%d %H:%M:%S", time.gmtime())
    check(c.run(f"sudo date -u -s '{now}'"), "set clock")
    sudo_auth()   # the clock jump invalidates sudo's cached credentials
    check(c.run("sudo apt-get update -qq && sudo apt-get install -y -qq curl openssh-server eject", 300), "apt-get install")

    step(f"install SSH key {a.pubkey}")
    key = a.pubkey.read_text().strip()
    check(c.run(f"mkdir -p ~/.ssh && chmod 700 ~/.ssh && echo '{key}' >> ~/.ssh/authorized_keys "
                "&& chmod 600 ~/.ssh/authorized_keys"), "install key")

    _, out = c.run("echo IP=$(ip -4 -br a show dev " + iface + " | awk '{print $3}' | cut -d/ -f1)")
    m = re.search(r"IP=([\d.]+)", out)
    if not m:
        sys.exit("Wi-Fi is up but no IPv4 address was found")
    ip = m.group(1)
    ssh = subprocess.run(["ssh", "-o", "BatchMode=yes", "-o", "StrictHostKeyChecking=accept-new",
                          "-o", "ConnectTimeout=8", f"{user}@{ip}", "true"])
    print(f"\nboard IP {ip}; ssh {'works' if ssh.returncode == 0 else 'FAILED (check the key and the PC network)'}")
    print(f"export BOARD_SSH={user}@{ip}")
    return ssh.returncode


if __name__ == "__main__":
    sys.exit(main())
