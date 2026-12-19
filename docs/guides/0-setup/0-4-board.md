# Set up the board: connect it, then Wi-Fi and SSH

This is step 4 of the [setup path](0-1-prerequisites.md). It has three sections that you do at different times:

- **Section A: connect the board.** Do it now. It needs only the board and the lab PC.
- **Section B: Wi-Fi and SSH.** Do it at REPLICATION step 3b, after you have built the kernel and flashed the SD card. It needs the driver package `aicpkg.tgz`, which is built against that kernel tree.
- **Section C: join the board to Tailscale.** Do it right after section B.

## Section A: connect the board

1. Connect the USB-UART cable from the board's UART port to the lab PC. Your user must be in the `dialout` group ([0-2](0-2-lab-pc-tools.md) step 3).
2. Plug in the USB Wi-Fi dongle (AIC8800D80). Power the board.
3. Open the serial console at 115200 baud, for example `picocom -b 115200 /dev/ttyUSB0`. The board's USB-Blaster III (USB ID `09fb:6026`) shows two ports, `ttyUSB0` and `ttyUSB1`; the console is `ttyUSB0`. If it is silent, try the other.

   On distributions where serial ports belong to the group `uucp` rather than `dialout` (Arch, for example), or if the port's permissions reset every time you plug it in, add a udev rule that gives the logged-in user access:

   ```bash
   echo 'SUBSYSTEM=="tty", ATTRS{idVendor}=="09fb", ATTRS{idProduct}=="6026", TAG+="uaccess"' \
     | sudo tee /etc/udev/rules.d/70-de25-nano-uart.rules
   sudo udevadm control --reload && sudo udevadm trigger
   ```

**Check:** the console reaches a `login:` prompt. Log in as `terasic` with your board password. A new board has the stock Terasic image. Its default password is in the Terasic board documentation. Set your own password and use SSH keys.

Close the terminal program afterwards. Only one program can hold the serial port, and the bootstrap script needs it.

## Section B: Wi-Fi and SSH

This section gives the board a Wi-Fi link and SSH, starting from only the USB-UART cable. One script does the steps that [2-04b](../2-remote-lab/2-04b-board-network-wifi.md) lists in its Quick path. After it runs, you work over SSH and no longer need the serial cable.

**Status:** the script's serial logic is tested against a simulated board (`test_board_bootstrap.py`). On a real board, our first replication run stopped in step 5 at a `[sudo] password` prompt: the clock jump ends the `sudo` session. The script now asks `sudo` for the password again after the clock step, and our second replication run went through all six steps on a freshly flashed board with no help. If the script stops, finish the remaining steps by hand from 2-04b.

**Time (our estimate):** about 10 minutes plus the transfer of the driver package (about 6 minutes per MB at 115200 baud).

### What you need

- The board booted from the SD card you built in REPLICATION step 3 (or the stock Terasic image), with the serial cable and the dongle connected as in section A. Plug the dongle in **before** you start the script: plugging it in during a transfer drops characters on the serial line and the md5 check fails.
- `aicpkg.tgz`, the dongle driver package. It holds `aic_load_fw.ko`, `aic8800_fdrv.ko`, the `aic8800D80` firmware folder and `aic.rules`. Build it on the lab PC against the kernel tree of [1-03a](../1-coredla-bringup/1-03a-sdcard-image-guide.md) section 4: 2-04b Quick path steps 1 and 2. Put it in `build/` at the repository root.
- An SSH key on the lab PC (`~/.ssh/id_ed25519.pub`). Create one with `ssh-keygen -t ed25519` if you have none.
- Python 3. The script uses only the standard library.

### Run it

Pass secrets in the environment, never as arguments:

```bash
export BOARD_PASSWORD='<BOARD_PASSWORD>'
export WIFI_PASSWORD='<your Wi-Fi password>'
cd 2-remote-lab/04-board-services
./board_bootstrap.py --port /dev/ttyUSB0 --pkg ../../build/aicpkg.tgz --ssid '<your SSID>'
```

If you pipe the output into a log (`| tee bootstrap.log`), run `set -o pipefail` first, or the shell reports `tee`'s exit status and a failed run looks successful.

The script asks `run it? [y/N]` before each step. Add `--yes` to skip the questions. The steps are:

1. Log in on the serial console.
2. Push `aicpkg.tgz` through the serial line and check its md5. A mismatch stops the script.
3. Install the driver, switch the dongle from fake CD-ROM mode to Wi-Fi mode, load the driver. This uses `sudo` on the board.
4. Join your Wi-Fi with `nmcli` and ping `1.1.1.1`.
5. Set the board clock from the lab PC, and install `curl`, `openssh-server` and `eject` (the dongle rule from step 3 runs `eject` to switch the dongle to Wi-Fi at every power-on). The stock board starts in 2023 and HTTPS downloads fail until the clock is right.
6. Add your public key to `~/.ssh/authorized_keys`.

At the end it prints the board's IP, tests SSH, and prints a line like:

```bash
export BOARD_SSH=terasic@192.168.1.57
```

Run that line in your shell. The scripts read `BOARD_SSH` from the environment first, then from [`lab.env`](../../../lab.env).

### Check

```bash
ssh "$BOARD_SSH" 'uname -r; ip -br a | grep wlx; ping -c2 1.1.1.1'
```

The board shows an address on a `wlx<mac>` interface and the ping succeeds.

### After the bootstrap

- The dongle comes back after a power cycle only if its mode switch and driver load run at boot: 2-04b section 6.
- Continue with section C below.
- The Wi-Fi link is much faster than the serial cable. Use it for all later file transfers and for the Mender deployments.

### If it stops

| message | cause | fix |
|---|---|---|
| `no match for ... last output` at login | wrong serial port, or the board is still booting | try the other `/dev/ttyUSB*`. Wait for the login prompt in a terminal program, close it, run again. |
| `md5 mismatch` | a character was lost on the line, often from plugging in the dongle during the transfer | run again with the dongle already plugged in. If it repeats, check the cable and that nothing else holds the port. |
| stops at `[sudo] password` after the clock step | the clock jump ended the `sudo` session (older script versions) | type the password on the console, or finish steps 5 and 6 by hand: `sudo apt-get install -y curl openssh-server`, then append your public key to `~/.ssh/authorized_keys` |
| `no wlx interface` | the dongle is not in Wi-Fi mode, or the module version does not match the kernel | 2-04b, "Fix the -dirty version tag" and step 2 |
| `nmcli connect failed` | wrong SSID or password, or a 5 GHz-only network | check the credentials. The dongle needs a network it can see. |
| `ssh FAILED` | lab PC and board are on different networks, or the key is not the default one | pass `--pubkey` with the key you use, and check the lab PC can reach the board's IP |
| `ssh FAILED` after `REMOTE HOST IDENTIFICATION HAS CHANGED` | you reflashed the board: it has a new SSH host key, but often the same IP | check the new key on the serial console (`ssh-keygen -lf /etc/ssh/ssh_host_ed25519_key.pub`), then `ssh-keygen -R <board IP>` and run the Check below. The bootstrap steps themselves are done. |

## Section C: join the board to Tailscale

This section puts the board on the same tailnet as the lab PC. After it, every machine reaches the board by the name `coredla`, from any network, and you need no port forwarding. The default `BOARD_SSH=terasic@coredla` in [`lab.env`](../../../lab.env) assumes this name.

**Recommended, not required.** The lab works without Tailscale if the lab PC and the board share a LAN: set `BOARD_SSH` and `BOARD_STREAM_URL` to the board's LAN address, and point `ServerURL` in `mender.conf` at an address the board can reach. We tested the setup only with Tailscale. Other machines you use, for example a laptop, can join the same tailnet to work on the board.

### What you need

- The lab PC signed in to Tailscale ([0-2](0-2-lab-pc-tools.md) step 3).
- The board on Wi-Fi with SSH (section B).
- A Tailscale pre-auth key, or a browser signed in to your Tailscale account. [2-05](../2-remote-lab/2-05-mender-ota-tailscale.md) section 2.1 shows both ways.

### Steps

1. In the Tailscale admin console, remove any old machine called `coredla`. Otherwise the board gets the name `coredla-1`.
2. On the board, switch to the legacy iptables back end. The board kernel has no nftables, so the default `iptables-nft` fails (`iptables --version`: `Failed to initialize nft: Protocol not supported`) and `tailscaled` restarts in a loop:

   ```bash
   sudo apt-get install -y iptables
   sudo update-alternatives --set iptables /usr/sbin/iptables-legacy
   sudo update-alternatives --set ip6tables /usr/sbin/ip6tables-legacy
   ```

3. On the board, install Tailscale and sign in with the name `coredla`. Follow [2-05](../2-remote-lab/2-05-mender-ota-tailscale.md) section 2.1. If you installed Tailscale before step 2, run `sudo systemctl restart tailscaled` after it.
4. On the lab PC, use the Tailscale name from now on:

   ```bash
   export BOARD_SSH=terasic@coredla
   ```

### Check

```bash
ssh "$BOARD_SSH" 'tailscale status | head -3; tailscale ip -4'
```

The command runs from the lab PC. The output lists `coredla` and the lab PC with `100.x` addresses.
