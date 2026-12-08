# Set up the Mender server, the Mender client and Tailscale

This guide sets up over-the-air updates for the board: a Mender Server on the lab PC, the Mender client on the board, and Tailscale as the private network between them. It is REPLICATION step 6.

**What you get:** the board shows up as an accepted device in the Mender UI, and it reaches the server over Tailscale with a real Let's Encrypt certificate. You need no port forwarding.

**Time:** about half a day, most of it the first server start and the Tailscale certificate.

| part | what it does | where |
|---|---|---|
| 1 | Docker, Tailscale with HTTPS certificates, the Mender Server v4 docker-compose stack | lab PC |
| 2 | Tailscale and the Mender client (`mender-client4`), `mender.conf`, a stable device identity | board |
| 3 | end-to-end checks | both |
| 4 | Wi-Fi as a fallback uplink (optional) | board |

## Before you start

- A lab PC with Ubuntu 24.04 LTS and at least 16 GiB RAM (the documented minimum of the compose stack).
- A Tailscale account with an identity-provider login. The free Personal plan is enough. Since Tailscale's April 2026 pricing update it allows six users and has no device limit.
- A board with a network uplink ([2-04b-board-network-wifi](2-04b-board-network-wifi.md) or Ethernet) and the board services from REPLICATION step 5.

**Names used in this guide.** Replace them with yours:

- Lab PC (Mender host) MagicDNS name: `mender-host.tailXXXX.ts.net`. Your tailnet name is on the DNS page of the Tailscale admin console.
- Board: `board-01`. Its Tailscale name must be `coredla` (see section 2.1).
- Board interfaces: `eth0` (onboard), `wlx<mac>` (USB Wi-Fi dongle, once its driver is up) and `tailscale0`. There is no `wlan0`.
- Commands need `sudo` or root where shown. Both machines may be amd64 or arm64.

## Design choice: the Tailscale certificate on the host

Run `tailscale cert` on the lab PC for its own MagicDNS name. Mount that certificate into Traefik, set `MENDER_HOSTNAME` to the same name, and point the board's `ServerURL` at `https://mender-host.tailXXXX.ts.net`. The certificate is a genuine Let's Encrypt certificate, so the board checks it against the system CA bundle. The client needs no custom `ServerCertificate`, and you skip the old self-signed `keys-generated/cert.crt` flow.

## What differs from older Mender documentation

Versions as checked in July 2026. Check `docs.mender.io` before a fresh build.

- **Server:** the repository is now `github.com/mendersoftware/mender-server`. The latest release was **v4.1.2** (2026-07-09). The official docs pin `v4.1.0` (`git clone -b v4.1.0 https://github.com/mendersoftware/mender-server.git mender-server` … `export MENDER_IMAGE_TAG=v4.1.0`). v4.1.2 is two patch releases newer and a drop-in replacement.
- **Gateway:** v4 uses **Traefik**, not the old nginx `mender-api-gateway`. The old `ALLOWED_HOSTS` variable and the `docker.mender.io` certificate mounts no longer apply.
- **Custom domain:** the v4 compose stack has no single "domain plus certificate" variable. Set `MENDER_HOSTNAME` and put your certificate in `compose/certs/`.
- **Client:** the package is `mender-client4`, with the systemd services `mender-authd` and `mender-updated` (not `mender-client`). It installs client 5.x: the newest we confirmed was **5.0.3**. The "4" names the architecture generation after 4.0, not the version.
- **APT repository:** since late 2025 the device repository is `downloads.mender.io/repos/device-components`. The old `downloads.mender.io/repos/debian` path returns HTTP 403.
- **Ubuntu:** 26.04 LTS "Resolute Raccoon" came out on 2026-04-23, with five years of security updates (to April 2031). Direct upgrades from 24.04 open only at the 26.04.1 point release (scheduled for 2026-08-06). This guide targets Ubuntu Server 24.04 LTS and notes where 26.04 differs.
- **Failover:** Tailscale does not switch between physical uplinks. NetworkManager route metrics do that on the board (Part 4). Tailscale then re-establishes its tunnel (direct, or through a DERP relay) over whichever uplink wins.

## Part 1: server setup (lab PC)

### 1.1 Prerequisites: Docker Engine + Compose plugin, resources

**Minimum resources for the Mender demo stack** (verbatim from docs.mender.io "Evaluation with Docker Compose"): "Architectures: x86_64, arm64 · 16 GiB RAM · 2 vCPUs · 50 GiB storage available for the containers. MongoDB 5.0+ requires a CPU with AVX support… a CPU type `x86-64-v3` is recommended." Software: Docker Engine ≥ v1.20 (i.e., current) and **Docker Compose ≥ v2.23.1** (the mender-server README/docs state: "Mender Server requires Docker Compose version v2.23.1 or newer").

> Gotcha: The 16 GiB figure is the documented minimum for the full eval stack (Mongo, NATS, MinIO, all microservices, GUI, Traefik). A board eval will run comfortably; do not try this on a 4 GiB VM — Mongo/NATS will OOM. (By contrast, a production Kubernetes install needs only "at least 4 GB of RAM, 4 vCPUs and 10 GB for the persistent volumes" per worker node — the compose eval stack is intentionally heavier because it packs everything onto one host.)

**Install Docker from the official apt repo (not snap, not Ubuntu's `docker.io`):**

```bash
# 1. Remove any distro/conflicting packages
for pkg in docker.io docker-doc docker-compose docker-compose-v2 podman-docker containerd runc; do
  sudo apt-get remove -y $pkg 2>/dev/null
done

# 2. Add Docker's official GPG key
sudo apt-get update
sudo apt-get install -y ca-certificates curl
sudo install -m 0755 -d /etc/apt/keyrings
sudo curl -fsSL https://download.docker.com/linux/ubuntu/gpg -o /etc/apt/keyrings/docker.asc
sudo chmod a+r /etc/apt/keyrings/docker.asc

# 3. Add the repository (uses your Ubuntu codename automatically: noble=24.04, resolute=26.04)
sudo tee /etc/apt/sources.list.d/docker.sources >/dev/null <<EOF
Types: deb
URIs: https://download.docker.com/linux/ubuntu
Suites: $(. /etc/os-release && echo "${UBUNTU_CODENAME:-$VERSION_CODENAME}")
Components: stable
Architectures: $(dpkg --print-architecture)
Signed-By: /etc/apt/keyrings/docker.asc
EOF
sudo apt-get update

# 4. Install Engine + CLI + containerd + Buildx + Compose plugin
sudo apt-get install -y docker-ce docker-ce-cli containerd.io docker-buildx-plugin docker-compose-plugin

# 5. Verify
sudo docker run hello-world
docker compose version   # must report v2.23.1 or newer

# 6. (Optional) run docker without sudo
sudo usermod -aG docker $USER && newgrp docker
```

> Package-name gotcha: Docker's repo uses `docker-compose-plugin` (invoked as `docker compose`). Ubuntu's repo uses `docker-compose-v2`. Do not mix the two families. On Ubuntu 26.04, cgroup v1 is removed and `/tmp` is tmpfs by default — neither affects Mender but is worth knowing for container debugging.

### 1.2 Install Tailscale on the host, enable MagicDNS + HTTPS certs

```bash
# Install (official script; auto-detects apt and adds Tailscale's repo)
curl -fsSL https://tailscale.com/install.sh | sh

# Bring up with a stable hostname; --ssh optional for admin convenience
sudo tailscale up --hostname=mender-host
```

Authenticate at the printed URL. Then, in the **Tailscale admin console** (https://login.tailscale.com/admin):

1. **DNS page** → ensure **MagicDNS** is enabled (default-on for tailnets created after 2022-10-20).
2. **DNS page → HTTPS Certificates → Enable HTTPS.** Acknowledge the notice that machine names + tailnet DNS name are published to the public Certificate Transparency ledger.
3. Note your tailnet name (shown on the DNS page), e.g. `tailXXXX.ts.net`. Your host's FQDN is `mender-host.tailXXXX.ts.net`.

Provision the certificate **on the host**:

```bash
# Run from a working directory you control, e.g. ~/mender-tls
mkdir -p ~/mender-tls && cd ~/mender-tls
sudo tailscale cert mender-host.tailXXXX.ts.net
# Produces: mender-host.tailXXXX.ts.net.crt  and  mender-host.tailXXXX.ts.net.key
```

> Gotcha: `tailscale cert` only works after HTTPS is enabled in the console AND MagicDNS is on. The cert is a real Let's Encrypt cert (90-day expiry) — see §1.4/Recommendations for renewal.

### 1.3 Obtain the Mender Open Source server (current repo/method)

The server is now consolidated in **`github.com/mendersoftware/mender-server`** (the old `mendersoftware/integration` layout and the nginx `mender-api-gateway` are legacy). The v4 stack uses **Traefik v3** as the API gateway.

```bash
cd ~
# Clone a pinned tag. Docs pin v4.1.0; v4.1.2 is the current latest patch.
git clone -b v4.1.2 https://github.com/mendersoftware/mender-server.git mender-server
cd mender-server
export MENDER_IMAGE_TAG=v4.1.2
```

> Gotcha: This docker-compose composition is **evaluation-only** per Mender. The README states verbatim: "We strongly advise using the helm chart for production setups. This docker composition is only meant for evaluation purposes." That is fine and expected for a single-board dev/eval deployment. The default demo brings up self-signed certs for `docker.mender.io`; we replace that below.

### 1.4 Serve Mender over the Tailscale domain (custom domain + real TLS)

This is the part with the most version drift. **In the v4.x compose stack there is no single "custom domain + cert" environment variable.** There are two independent levers:

- **`MENDER_HOSTNAME`** — the public hostname baked into every Traefik router rule. The compose file templates each rule as `Host(\`${MENDER_HOSTNAME:-docker.mender.io}\`) || Host(\`localhost\`) ...`.
- **Traefik's TLS file provider** — the cert Traefik serves is defined in `compose/config/traefik/tls.yaml`, and cert files live in `compose/certs/` (bind-mounted read-only to `/etc/traefik/certs` in the Traefik container). The demo cert/key are `compose/certs/mender.crt` and `compose/certs/mender.key`.

The Traefik service in v4.x is defined (abridged, verbatim keys) as:

```yaml
  traefik:
    image: traefik:v3.6.13
    command:
      - --entrypoints.websecure.address=:443
      - --entrypoints.websecure.http.tls=true
      - --entrypoints.websecure.asDefault=true
      - --providers.file.directory=/etc/traefik/config
      - --providers.docker=true
      - --providers.docker.exposedByDefault=false
    volumes:
      - ./compose/config/traefik:/etc/traefik/config:ro
      - ./compose/certs:/etc/traefik/certs:ro
      - /var/run/docker.sock:/var/run/docker.sock:ro
    ports:
      - 443:443
      - 80:80
```

**Simplest working approach — overwrite the demo cert files (Option A):**

```bash
cd ~/mender-server
# Copy the Tailscale-issued cert/key onto the filenames tls.yaml already references
sudo cp ~/mender-tls/mender-host.tailXXXX.ts.net.crt compose/certs/mender.crt
sudo cp ~/mender-tls/mender-host.tailXXXX.ts.net.key compose/certs/mender.key
```

Because `compose/config/traefik/tls.yaml` already points the default store at `/etc/traefik/certs/mender.crt` + `mender.key`, no further TLS edit is needed. The `tls.yaml` uses standard Traefik v3 dynamic-config syntax:

```yaml
tls:
  stores:
    default:
      defaultCertificate:
        certFile: /etc/traefik/certs/mender.crt
        keyFile: /etc/traefik/certs/mender.key
  certificates:
    - certFile: /etc/traefik/certs/mender.crt
      keyFile: /etc/traefik/certs/mender.key
```

**Explicit approach (Option B):** keep your files under their own names in `compose/certs/` and edit `compose/config/traefik/tls.yaml` to reference `/etc/traefik/certs/mender-host.tailXXXX.ts.net.crt` and `.key`. Traefik's file provider watches `/etc/traefik/config` and reloads on change.

**Set the hostname and the hard-coded fallbacks via an override** so you never edit the tracked compose file. Create `docker-compose.override.yml`:

```yaml
# ~/mender-server/docker-compose.override.yml
services:
  mender-deployments:
    environment:
      DEPLOYMENTS_PRESIGN_URL_HOSTNAME: "mender-host.tailXXXX.ts.net"
      DEPLOYMENTS_AWS_EXTERNAL_URI: "https://mender-host.tailXXXX.ts.net"
  workflows-worker:
    environment:
      WOKRFLOWS_MENDER_URL: "https://mender-host.tailXXXX.ts.net"   # NB: "WOKRFLOWS" typo is in the upstream file — keep it
```

Then export the hostname before starting:

```bash
export MENDER_HOSTNAME=mender-host.tailXXXX.ts.net
```

> Gotchas: (1) The `WOKRFLOWS_MENDER_URL` misspelling is literally in the upstream compose — copy it exactly or the override won't match. (2) `DEPLOYMENTS_PRESIGN_URL_HOSTNAME`/`DEPLOYMENTS_AWS_EXTERNAL_URI` default to `docker.mender.io`/`s3.docker.mender.io`; if you skip them, artifact downloads (presigned MinIO URLs) will hand the device an unreachable hostname and deployments will fail at the download step even though auth/inventory work. (3) Since everything is single-host and reached over the tailnet, you do not need a separate `s3.` name — routing all of it through the one MagicDNS host is fine for eval.

### 1.5 Bring it up, verify, create the admin user

```bash
cd ~/mender-server
export MENDER_IMAGE_TAG=v4.1.2
export MENDER_HOSTNAME=mender-host.tailXXXX.ts.net

docker compose up -d

# Watch health
docker compose ps
docker compose logs -f traefik        # Ctrl-C when you see it serving :443
```

Create the initial admin user (v4.1.x form, from the docs — one-off container via `run`):

```bash
MENDER_USERNAME=admin@example.com
MENDER_PASSWORD='PleaseReplaceWithASecurePassword'
docker compose run --name create-user useradm create-user \
  --username "$MENDER_USERNAME" --password "$MENDER_PASSWORD"
```

(Equivalent alternative if `useradm` is already running: `docker compose exec useradm useradm create-user --username ... --password ...` — note `useradm` appears twice: service name then binary.)

From a Tailscale-connected browser, open **`https://mender-host.tailXXXX.ts.net`** and log in. Because the cert is a real Let's Encrypt cert for that exact name, there should be **no** browser warning (unlike the demo self-signed default).

Verify containers are healthy:

```bash
docker compose ps          # every service Up / healthy
# The gateway is Traefik; there is no nginx mender-api-gateway in v4.
```

### 1.6 Firewall / UFW on the host

Key facts:

- The board reaches the server **over the tailnet only** — you do **not** need to expose 443 to the public internet. This is the main security win of the Tailscale approach.
- **Docker bypasses UFW** by writing its own iptables rules (published container ports are reachable regardless of UFW `deny`). Do not rely on UFW alone to "close" 443.

Recommended posture for an eval host:

```bash
sudo ufw default deny incoming
sudo ufw default allow outgoing
sudo ufw allow in on tailscale0                 # trust the tailnet interface
sudo ufw allow 22/tcp                            # SSH (or restrict to tailscale0 too)
sudo ufw enable
```

Tailscale itself needs only **outbound 443** to the coordination/DERP servers and, for direct connections, **outbound UDP 41641** (open it inbound too if you want to favor direct over relayed). To actually prevent public reach of Docker-published ports, either bind Mender's Traefik to the tailscale interface or add a `DOCKER-USER` iptables rule; for eval, keeping the host off any public IP (or behind a NAT with no forward) plus `ufw` is typically sufficient. [assumption] Your eval host is not on a public IP with inbound 443 forwarded.

---

## Part 2: client setup (board)

### 2.1 Install Tailscale, pre-auth key, boot persistence

**Before you start (board side).** The board needs working internet (see `2-04b-board-network-wifi.md`, "Quick path"), a correct clock, and `curl` (stock image: `sudo apt-get install -y curl`). You type these commands on the board's console (serial cable or ssh), not on your PC.

**Two ways to sign the board in to your Tailscale account.** Use either one with `tailscale up` below:
- *Login URL (no secret to handle, good for a one-off board):* run `sudo tailscale up --hostname=coredla` with no key. It prints `To authenticate, visit: https://login.tailscale.com/a/...`. Open that link in any browser where you are logged in to Tailscale and approve. The command itself may time out after ~20 s with `timeout waiting for Tailscale service to enter a Running state`; that is normal, the link stays valid.
- *Pre-auth key (no browser, good for scripts and reflashed boards):* generate it as follows, then add `--authkey=...`.

Generate a **reusable pre-auth key** in the admin console: **Settings → Keys → Generate auth key** (https://login.tailscale.com/admin/settings/keys). Choose **Reusable** (and optionally Ephemeral=off so the node persists). Copy the `tskey-auth-…` value.

On the board:

```bash
curl -fsSL https://tailscale.com/install.sh | sh

# Enable the daemon at boot and bring the node up non-interactively
sudo systemctl enable --now tailscaled
sudo tailscale up --authkey=tskey-auth-XXXXXXXXXXXX --hostname=coredla
```

`tailscaled` is enabled as a systemd service by the installer; `systemctl enable --now tailscaled` guarantees boot persistence. Credentials are stored locally so the node reconnects automatically on reboot.

Verify:

```bash
tailscale status         # should list coredla and mender-host with 100.x addresses
# The Tailscale name must be `coredla` (BOARD_SSH in lab.env defaults to terasic@coredla); board-01 is only the physical label.
# If another machine named `coredla` already exists in the admin console (e.g. a second board you keep) the new node becomes `coredla-1`: set BOARD_SSH=terasic@coredla-1 (and BOARD_STREAM_URL) in lab.env for that board.
tailscale ip -4
```

> **Gotcha (de25-nano / boards with trimmed kernels): `tailscaled` crash-loops with `503 Service Unavailable: no backend`.**
> `tailscale up` fails immediately after `enable --now` with `failed to connect to local tailscaled ... 503 Service Unavailable: no backend`, and `systemctl status tailscaled` shows a high restart counter. Root cause: `journalctl -u tailscaled -n 50` shows `router: ... could not setup netfilter: could not get iptables version: exit status 1`, and `sudo iptables --version` shows `Failed to initialize nft: Protocol not supported` — the board's kernel has no `nf_tables` support, so the iptables-nft backend tailscaled defaults to can't init, and the daemon dies before its backend comes up.
>
> Fix: switch the host to the legacy iptables backend, which doesn't touch nftables:
>
> ```bash
> sudo update-alternatives --set iptables /usr/sbin/iptables-legacy
> sudo update-alternatives --set ip6tables /usr/sbin/ip6tables-legacy
> sudo iptables --version   # should print "(legacy)", no nft error
> sudo systemctl restart tailscaled
> sudo tailscale up --authkey=tskey-auth-XXXXXXXXXXXX --hostname=coredla
> ```
>
> If `update-alternatives --list iptables` has no `iptables-legacy` entry (package not installed) or the kernel lacks `ip_tables.ko` too, skip netfilter setup entirely instead: add `FLAGS="--netfilter-mode=off"` to `/etc/default/tailscaled`, then restart. This forgoes MASQUERADE/subnet-router features tailscaled would otherwise manage, which a plain client-only board (this guide's setup) doesn't need.

### 2.2 Install the Mender client (current method)

Set up the **new** device-components APT repo and install `mender-client4`:

```bash
# Dependencies
sudo apt-get update
sudo apt-get install -y --no-install-recommends apt-transport-https ca-certificates curl gnupg jq

# Mender GPG key (verify fingerprint E6C8 5734 5575 F921 8396 5662 2407 2B80 A1B2 9B00)
curl -fsSL https://downloads.mender.io/repos/debian/gpg | sudo tee /etc/apt/trusted.gpg.d/mender.asc >/dev/null
gpg --show-keys --with-fingerprint /etc/apt/trusted.gpg.d/mender.asc

# Remove any stale old-repo lines
sudo sed -i.bak -e "\,https://downloads.mender.io/repos/device-components,d" /etc/apt/sources.list 2>/dev/null || true

# Add the device-components repo for your Ubuntu release (match your board's actual codename,
# check with `lsb_release -c` — do not assume 24.04 just because that's the guide's target):
# Ubuntu 22.04 (jammy):
echo "deb [arch=$(dpkg --print-architecture)] https://downloads.mender.io/repos/device-components ubuntu/jammy/stable main" \
  | sudo tee /etc/apt/sources.list.d/mender.list
# Ubuntu 24.04 (noble): replace 'jammy' with 'noble'
# Ubuntu 26.04 (resolute): replace 'jammy' with 'resolute'

sudo apt-get update
sudo apt-get install -y mender-client4
```

Alternatively the convenience script: `curl -fLsS https://get.mender.io -o get-mender.sh` then (after inspecting it) `sudo bash get-mender.sh mender-client4`.

> Gotchas: (1) Old guides use `mender-client` (the pre-4.0 Go client) — that's a different, legacy package. Use **`mender-client4`**. (2) The `/repos/debian` device path is dead (403); you must use `/repos/device-components`. (3) The GPG key URL is still under `/repos/debian/gpg` even though the package repo moved — that's correct. (4) **Codename mismatch breaks dependency resolution, not the apt-get update step.** `apt-get update` succeeds fine against the wrong codename's repo (it's a valid repo, just for a different release) — the failure only shows up at `apt-get install` as unmet deps like `libc6 (>= 2.38) but 2.35-... is to be installed`. On a jammy (22.04) board, pointing at `ubuntu/noble/stable` pulls packages built against glibc 2.38+/libstdc++ 13+, which jammy's 2.35/12.3 base can't satisfy — confirmed on a de25-nano board (jammy) in 2026-07: switching the repo line to `ubuntu/jammy/stable` fixed it immediately, no OS upgrade needed. Always verify with `lsb_release -c` on the actual board before picking the repo suffix.

### 2.3 Configure `/etc/mender/mender.conf`

Use `mender-setup` (the standalone tool in 4.x/5.x; on clients < 4.0 it was `mender setup`). For a self-hosted **open-source** server with a CA-valid cert, you point at the server URL and need **no** tenant token and **no** custom server cert:

```bash
DEVICE_TYPE="board-01-eval"
SERVER_URL="https://mender-host.tailXXXX.ts.net"

sudo mender-setup \
  --device-type "$DEVICE_TYPE" \
  --server-url "$SERVER_URL" \
  --server-cert=""
```

Then hand-tune `/etc/mender/mender.conf` for WAN-failover resilience. A complete open-source config:

```json
{
  "ServerURL": "https://mender-host.tailXXXX.ts.net",
  "UpdatePollIntervalSeconds": 1800,
  "InventoryPollIntervalSeconds": 28800,
  "RetryPollIntervalSeconds": 300,
  "RetryPollCount": 10
}
```

Executable command:
```bash
sudo jq '. + {
  "UpdatePollIntervalSeconds": 1800,
  "InventoryPollIntervalSeconds": 28800,
  "RetryPollIntervalSeconds": 300,
  "RetryPollCount": 10
}' /etc/mender/mender.conf | sudo tee /etc/mender/mender.conf.tmp >/dev/null && sudo mv /etc/mender/mender.conf.tmp /etc/mender/mender.conf

```

Field notes (from Mender docs):

- **`TenantToken` is NOT needed** for open-source/self-hosted — it's a hosted-Mender/multi-tenant concept. Omit it.
- **`UpdatePollIntervalSeconds`: 1800** (30 min) — documented production default. Demo mode uses far more aggressive values; don't ship those.
- **`InventoryPollIntervalSeconds`: 28800** (8 h) — documented default.
- **`RetryPollIntervalSeconds`: 300** — max backoff between retries when contacting the server. Minimum enforced value is 60 s (anything lower is ignored and treated as 60). Backoff starts at 60 s, doubles every 3 failures up to this ceiling.
- **`RetryPollCount`: 10** — max attempts per server contact before giving up that cycle. If 0/unset, the client computes `3 * ceil(log2(RetryPollIntervalSeconds) + 1)`. Setting it explicitly (e.g. 10) gives predictable, resilient behavior across a WAN failover window. Introduced in client 3.3+.

> Resilience rationale: With a 5-minute retry ceiling and 10 retries, a transient uplink switch (Ethernet→WiFi→hotspot) will not fail an in-flight authorization/poll — the client keeps retrying across the ~minutes-long window it takes routes to re-converge and Tailscale to re-establish. Because the ServerURL is a stable MagicDNS name, the IP the client dials is constant regardless of which uplink is active. This window is now a real path on board-01, not hypothetical — see §4.1: on power cycle the WiFi uplink is briefly absent until the dongle's udev-triggered mode switch completes, which is exactly the kind of transient gap this retry config is meant to survive.

### 2.4 Restart / enable the correct systemd services

In client 4.0+ the monolithic `mender`/`mender-client` was split into two daemons: **`mender-authd`** (auth/server comms) and **`mender-updated`** (update engine). The `mender-client` service no longer exists on `mender-client4`.

```bash
sudo systemctl enable mender-authd mender-updated
sudo systemctl restart mender-authd mender-updated

# Verify
systemctl is-active mender-authd     # active
systemctl is-active mender-updated   # active
systemctl is-enabled mender-authd    # enabled
```

> Gotcha: Any older script that does `systemctl restart mender-client` or `journalctl -u mender-client` will silently do nothing useful on a 4.x/5.x device. Use `mender-authd`/`mender-updated`. Logs: `journalctl -u mender-updated -f` and `journalctl -u mender-authd -f`.

### 2.5 Device authentication / acceptance workflow

On first start the client generates an RSA/EC keypair, POSTs an auth request, and the server records it as **pending** (HTTP 401 to the device until accepted). To accept:

**Via UI:** Open `https://mender-host.tailXXXX.ts.net` → **Devices → Pending** → select the device → inspect its identity → **Accept**. It moves to the accepted group and begins reporting inventory within an inventory-poll cycle.

**Via API / mender-cli (optional automation):** authenticate to the management API and PUT the auth set status to `accepted`. mender-cli (`mender-cli login`, then the devices endpoints) or a raw `curl` against `/api/management/v2/devauth/devices/{id}/auth/{aid}/status` with body `{"status":"accepted"}` both work. For a single eval board the UI is fastest; the API path matters if you preauthorize at manufacture time.

> Note: For fully hands-off onboarding you can **preauthorize** — submit the device's identity + public key before it boots so it flips straight to accepted. That's optional for a single board.

### 2.6 Stable device identity (fix: device re-pends on every reboot)

> **Gotcha (de25-nano, confirmed 2026-07): board re-appears as a new pending device after every reboot.** Root cause: the stock `/usr/share/mender/identity/mender-device-identity` script keys device identity off the `eth0` MAC address, and this board's MAC is locally-administered (randomized) each boot — confirmed via `sh /usr/share/mender/identity/mender-device-identity` returning a different `mac=` value pre/post reboot (e.g. `fa:1a:...`, first-octet low bit set = locally-administered). Since Mender's device ID is derived from identity data, a changed MAC means a brand-new device record every reboot.

Fix: repoint the identity script at an immutable, boot-stable ID instead of the MAC. `/etc/machine-id` works if it survives reboot on your image (verify first — some stateless/overlay rootfs images regenerate it every boot, in which case use a hardware-burned ID like the eMMC CID instead: `cat /sys/block/mmcblk0/device/cid`).

```bash
# 1. verify /etc/machine-id is stable — run, reboot, run again, diff
cat /etc/machine-id

# 2. back up and patch the identity script
sudo cp /usr/share/mender/identity/mender-device-identity /usr/share/mender/identity/mender-device-identity.bak

sudo tee /usr/share/mender/identity/mender-device-identity > /dev/null << 'EOF'
#!/bin/sh
set -ue
echo "mac=$(cat /etc/machine-id)"
EOF
sudo chmod +x /usr/share/mender/identity/mender-device-identity

# 3. verify output, then re-trigger auth
sh /usr/share/mender/identity/mender-device-identity
sudo systemctl restart mender-authd
journalctl -u mender-authd -f
```

> Note: identity is read by **`mender-authd`**, not `mender-updated` — restarting the wrong daemon (or a nonexistent `mender-client.service`) does nothing. `systemctl list-units --type=service | grep -i mender` shows the real unit names on 4.x/5.x (`mender-authd`, `mender-updated`).
>
> Why this fix also protects the WiFi path (2-04b): the `wlx<mac>`-named dongle interface's MAC is a real, stable hardware MAC (unlike `eth0`'s randomized one on this board), so it was never the source of the re-pending bug — but it's worth confirming your identity script isn't accidentally keyed off whichever interface happens to be up first if you ever add a third uplink. Keying off `/etc/machine-id` (interface-independent) sidesteps that class of bug entirely.

After this, reboot and confirm in the UI the board keeps its **same** device ID and stays Accepted — no new pending row. Reject/decommission any stale duplicate device records accumulated from prior reboots. This edit lives on the running rootfs only; if the board image is rebuilt/reflashed, bake the same identity-script change into the image (meta-layer/rootfs overlay) so it isn't lost.

---

## Part 3: end-to-end checks

Run these in order; each isolates one layer.

**1. Tailscale connectivity (both directions):**

```bash
# On the board:
tailscale status              # mender-host listed, shows 'active; direct ...' or 'relay ...'
tailscale ping mender-host    # 'pong ... via <ip>:<port>' = direct; 'via DERP(xxx)' = relayed
```

Either direct or relay is fine functionally; direct is lower-latency. Run `tailscale ping` a few times — Tailscale keeps attempting NAT traversal, so a connection that starts on DERP may upgrade to direct. If it stays on DERP, both ends are likely behind hard/symmetric NAT — traffic still flows. `tailscale netcheck` diagnoses NAT type.

**2. TLS cert validity from the board (independent of Mender):**

```bash
# Should complete the handshake with no verify error and show your MagicDNS CN/SAN:
echo | openssl s_client -connect mender-host.tailXXXX.ts.net:443 -servername mender-host.tailXXXX.ts.net 2>/dev/null \
  | openssl x509 -noout -subject -issuer -dates
# Issuer should be Let's Encrypt; dates within the 90-day window.
curl -sSf https://mender.example.ts.net/ >/dev/null && echo "TLS+HTTP OK"
```

If `curl` fails with a cert error, MagicDNS/HTTPS isn't fully propagated or you copied the wrong cert into `compose/certs/`.

**3. Mender client authenticating + polling over the Tailscale name:**

```bash
# On the board:
journalctl -u mender-authd -f
#  -> expect 'authorized' / successful auth once you Accept in the UI
journalctl -u mender-updated -f
#  -> expect periodic 'update check' / inventory submission with no x509 or DNS errors
```

In the UI the device shows **accepted** and its **inventory** tab populates (hostname, device_type, network). That confirms the full path: board → tailnet → MagicDNS → Traefik(TLS) → useradm/deviceauth/inventory.

**3b. Identity stability across reboot:** reboot the board, then repeat the identity check — confirm the device stays the same accepted record instead of re-appearing pending (see §2.6 if it doesn't).

**3c. WiFi uplink smoke test (2-04b) — do not skip, and verify the DATA PATH not just the link:** with Ethernet unplugged (or `nmcli con down "Wired connection 1"`), confirm the dongle is in WiFi mode (`ip -br link show | grep wlx` shows the interface; `nmcli -t -f DEVICE,STATE dev` shows it `connected`), then repeat checks 1–3 above over WiFi only. **Critical:** do not trust `connected`+valid-IP alone — check the receive path with `ping -I wlx<mac> <gateway-ip>` and `ip neigh show <gateway-ip> dev wlx<mac>` (expect 0% loss and `REACHABLE`). On board-01 an earlier run of this test failed and went offline ~6 min (section 4.3); that was the driver RX buffer-pool leak, since fixed (section 4.2). A dead RX path shows `FAILED`/`Destination Host Unreachable` and looks exactly like AP L2 isolation — if you see that on the patched driver, check `sudo dmesg | grep rxbuff` and section 4.2 before blaming the AP.

**4. Deployment smoke test (optional but recommended):** upload/deploy a trivial application (e.g. a `deb` or docker-compose update-module artifact) to confirm the **download** step works — this is what catches a missing `DEPLOYMENTS_PRESIGN_URL_HOSTNAME` override (auth/inventory can be green while downloads 404 on `docker.mender.io`).

---

## Part 4: Wi-Fi as a fallback uplink (optional, board)

Tailscale rides on top of whatever default route exists; it does **not** choose or fail over your physical uplink. Give the board deterministic uplink preference with **route metrics** (lower metric = higher priority): Ethernet best, WiFi next, cellular/hotspot last.

> **Board gotcha (de25-nano, confirmed 2026-07):** this guide originally assumed **netplan**, but the de25-nano's Ubuntu image has no `/etc/netplan/` and no `netplan` binary at all — `sudo netplan try` fails with `netplan: command not found`. Networking on this board is managed by **NetworkManager** (`systemctl is-active NetworkManager` → `active`; `systemd-networkd` → `inactive`). Use `nmcli`, not netplan, on this board.

### 4.1 Wi-Fi uplink and route metrics

Bring up the dongle first with [2-04b-board-network-wifi](2-04b-board-network-wifi.md). Two facts from that guide matter here:

- **The interface is `wlx<mac>`** (for example `wlx6c1ff78b5bf8`), not `wlan0`. The driver's udev rename rule targets only the CUDY WU900 (`368b:8d81`), not this dongle (`a69c:8d80`). Check the name with `ip -br link show` and use it in every command below.
- **The interface appears late.** The dongle starts as USB mass storage after every power loss, and a udev rule switches it to Wi-Fi mode when it enumerates. For a short time after power-on or a replug, the interface does not exist yet. The retry settings in section 2.3 (`RetryPollIntervalSeconds`, `RetryPollCount`) cover that gap.

**Set the metric on the existing wired connection:**

```bash
# 1. Find the NetworkManager connection profile bound to eth0
nmcli -t -f NAME,DEVICE con show
#  -> e.g. "Wired connection 1:eth0"

# 2. Set its route metric explicitly (100 = preferred/primary uplink)
sudo nmcli con mod "Wired connection 1" ipv4.route-metric 100
sudo nmcli con up "Wired connection 1"

# 3. Verify
ip route   # default route via eth0 should show "metric 100"
```

**WiFi uplink (dongle from §4.1) — set up the connection profile and give it a higher (lower-priority) metric:**

```bash
# 0. Confirm the dongle is in WiFi mode and named as expected (see §4.1)
ip -br link show                          # look for wlx<mac>, not wlan0
nmcli -t -f DEVICE,STATE dev              # wlx<mac> should show as 'disconnected' or 'connected', not 'unavailable'

# 1. Create/connect the WiFi profile (first time only — replace SSID/password)
sudo nmcli dev wifi connect "YOUR_SSID" password "YOUR_PASSWORD" ifname wlx<mac>

# 2. Find the resulting connection profile name
nmcli -t -f NAME,DEVICE con show

# 3. Set its metric higher than Ethernet's (200 = fallback uplink)
sudo nmcli con mod "YOUR_SSID" ipv4.route-metric 200
sudo nmcli con up "YOUR_SSID"

# 4. A third uplink (e.g. USB cellular hotspot), if added later, would get ipv4.route-metric 300
```

```bash
# Verify both routes coexist with the expected priority
ip route
#  default via <gw> dev eth0 metric 100
#  default via <gw> dev wlx<mac> metric 200
```

When the primary drops **and the fallback uplink actually has a working path to the internet**, the kernel falls back to the next-lowest metric automatically; Tailscale re-establishes over the new path (briefly via DERP, then upgrading to direct if possible), and because the Mender `ServerURL` is a stable MagicDNS name, the client's retry loop (§2.3) rides through the switch. Section 4.3 shows how a dead Wi-Fi data path broke that assumption on board-01.

> Notes/caveats: (1) `nmcli con mod ... ipv4.route-metric` works for both DHCP and static NetworkManager profiles — no separate syntax needed for static IPs (unlike the netplan case). (2) Pure metric-based failover switches on *link* loss, not on "internet is up but this uplink is black-holing." For dead-gateway detection, add `keepalived` or a health-check script that adjusts the metrics. Section 4.3 shows why this matters. (3) Metrics give preference, not load-balancing. (4) If a future board/image in this family *does* ship netplan (e.g. a stock Ubuntu Server 24.04 install rather than the vendor de25-nano image), the original netplan approach applies instead — check `dpkg -l | grep -iE 'networkd|network-manager|netplan'` and `systemctl is-active systemd-networkd NetworkManager` first to pick the right tool before assuming either. (5) **The dongle's driver/mode-switch setup (2-04b) is a per-board, per-image concern** — if board-01's rootfs is rebuilt or reflashed, the udev rule, the built `.ko`, and its `depmod` registration all need to be re-baked in (or the driver rebuilt against the new kernel tree), or the dongle silently reverts to appearing as a USB mass-storage device with no WiFi interface at all.

### 4.2 Check the Wi-Fi data path and recover the dongle

A Wi-Fi link can show `connected` with a DHCP address while it receives nothing. Always check the data path, as in step 5 below, not only the link state.

The dongle firmware sometimes wedges at init. Every probe then fails with `-110 err_lmac_reqs`, and no `wlx` interface appears. A warm `sudo reboot` does not clear it, and neither does a software USB re-enumeration (`echo 0/1 > /sys/bus/usb/devices/1-1/authorized`, driver `unbind`/`bind`). Only a physical VBUS cut clears it: unplug and replug the dongle, or power the board off. The board has no `uhubctl`, and the port has no software VBUS control. So Wi-Fi cannot yet recover from a wedge without someone at the board. A powered USB hub with per-port switching and `uhubctl` would close this gap. We have not tried it.

**Bring-up and check:**

```bash
# 1. interface should exist on its own after boot (udev mode-switch + auto-load)
ip -br link show | grep wlx

# 2. if NO wlx interface and dmesg shows "err_lmac_reqs" / "errno -110":
#    firmware is wedged — a warm reboot or sysfs rebind will NOT help.
#    Physically unplug/replug the dongle (or full board power-cycle). Only that cuts VBUS.

# 3. explicit rescan before connecting (con up without one races the first scan)
sudo nmcli dev wifi rescan ifname wlx6c1ff78b5bf8
sleep 5
nmcli -f SSID,SIGNAL dev wifi list ifname wlx6c1ff78b5bf8 | grep pinkdolphin1

# 4. bring up
sudo nmcli con up pinkdolphin1

# 5. verify the DATA PATH, not just the link (this is the check that matters):
ping -I wlx6c1ff78b5bf8 -c 5 192.168.68.1        # expect 0% loss
ip neigh show 192.168.68.1 dev wlx6c1ff78b5bf8   # expect REACHABLE, not FAILED
sudo dmesg | grep -c "rxbuff list is empty"      # expect 0
```

### 4.3 History: the first failover test (2026-07-23 and 24)

We set the metrics as in section 4.1 (100 for `eth0`, 200 for the Wi-Fi connection), then ran `sudo nmcli con down "Wired connection 1"` to simulate an Ethernet loss. The board dropped off Tailscale for about 6 minutes. `tailscaled` logged `network is unreachable` and `no route to host` for every DERP region. The board came back only when `eth0` got a new DHCP lease on its own. Wi-Fi showed `connected`, with an address and a default route, the whole time. `ip neigh` showed the gateway `FAILED` on the Wi-Fi interface and `REACHABLE` on `eth0`.

We first blamed client isolation on the access point. That was wrong. The cause was an RX buffer-pool leak in the out-of-tree driver: receive dies about 72 s after association, while transmit and the association stay up. A board that sends ARP requests but never receives the replies looks exactly like an isolated client. The fix is the "RX buffer-pool leak" patch in [2-04b-board-network-wifi](2-04b-board-network-wifi.md).

Also ruled out on the way:

- **ARP offload.** A `MM_SET_ARPOFFLOAD_REQ` timeout appeared about 4 s after association. A rebuild with `make CONFIG_ARP_OFFLOAD=n` changed nothing.
- **`CONFIG_PREALLOC_RX_SKB=n`.** With it, firmware init fails with `-110`. Keep the preallocated pool and fix the drain instead.
- **Firmware power save** (`ps_on=0`). No effect on the leak.

With the patch, a 110 s `ping -I wlx<mac>` to the gateway lost 0 packets, and so did a 4000-packet flood (`ping -f -s 1472`). The buffer pool never ran out.

## Recommendations


**Do this, in order:**

1. **Start on Ubuntu 24.04 LTS** for both host and board unless you have a specific 26.04 need. 24.04 has broader third-party validation; 26.04's Rust-coreutils/sudo-rs and cgroup-v1 removal add avoidable variables to an eval. (Also note in-place 24.04→26.04 upgrades only open at the 26.04.1 point release on 2026-08-06.)
2. **Bring up Tailscale + HTTPS certs first**, confirm `tailscale cert` succeeds, *then* deploy Mender. TLS is the most common failure point; isolate it early.
3. **Pin Mender to a specific tag** (`v4.1.2`) rather than tracking a branch, so your eval is reproducible. Fall back to the docs' `v4.1.0` only if you hit an undocumented regression.
4. **Use the cert-overwrite approach (Option A)** for TLS — fewer moving parts than editing `tls.yaml`. Automate the 90-day renewal now (don't defer it): a `systemd timer` that runs `tailscale cert`, copies into `compose/certs/`, and `docker compose restart traefik`.
5. **Verify layer-by-layer** using Part 3 before deploying any artifact. If auth works but deployments fail, the culprit is almost always the `DEPLOYMENTS_PRESIGN_URL_HOSTNAME`/`DEPLOYMENTS_AWS_EXTERNAL_URI` overrides.
6. **Test failover end to end.** Pull Ethernet and run the Part 3 checklist over Wi-Fi only. Confirm that Tailscale and Mender both ride through the switch. Check the data path (`ping -I <wifi-iface> <gateway>`, `ip neigh` → `REACHABLE`), not only the link (section 4.2).
7. **Do not rely on Wi-Fi to recover by itself** until the `-110 err_lmac_reqs` init wedge is solved (section 4.2).

**Thresholds that change the plan:**

- **Moving beyond eval / to any production intent:** abandon docker-compose and move to the **Kubernetes/Helm** chart — Mender's README explicitly states the compose stack "is only meant for evaluation purposes," and the Helm chart *does* have first-class `MENDER_SERVER_URL`/ingress+cert-manager TLS. Production K8s needs only ~4 GB RAM / 4 vCPU / 10 GB PV per worker node. That's the point to switch.
- **Host RAM < 16 GiB:** don't proceed; the compose stack's documented minimum is 16 GiB. Resize the VM first.
- **Board on hard-NAT cellular that never goes direct:** if DERP latency hurts deployment throughput, stand up a **Tailscale subnet router / peer relay** on a well-connected node.
- **Dongle needs re-setup** (kernel rebuilt, board reflashed, new/different dongle model): redo the mode-switch + rebuild the `.ko` against the current kernel tree (2-04b), and re-check the `cfg80211_cac_event` signature before assuming the same patch applies unchanged.

## Caveats

- **Eval-only stack.** The docker-compose composition is documented by Mender as evaluation-only and is not optimized/hardened for production. This guide honors that scope.
- **Version drift is real.** Mender restructured repos (integration → mender-server) and split the client (mender → mender-authd/mender-updated), and the APT repo moved (debian → device-components) in late 2025. Commands here reflect July 2026 state; re-check `docs.mender.io` before a fresh build.
- **`tls.yaml` exact contents unverified byte-for-byte.** The cert mount point (`/etc/traefik/certs`) and demo filenames (`mender.crt`/`mender.key`) are confirmed; if upstream renames them in a later patch, open `compose/config/traefik/tls.yaml` and match the `certFile`/`keyFile` paths. This is the one place to double-check against your exact checkout. Likewise the `traefik:v3.6.13` tag is from current `main`; the frozen v4.1.x tag may pin a slightly earlier v3.x — the config approach is identical.
- **The `WOKRFLOWS_MENDER_URL` typo** is in the upstream compose as of the versions inspected; if a future release fixes the spelling, update your override accordingly.
- **Ubuntu 26.04 is very new** (April 2026). Package availability for `mender-client4` on `ubuntu/resolute` is confirmed in Mender's repo layout, but broader ecosystem maturity on 26.04 is still settling — another reason to prefer 24.04 for eval.
- **Public CT ledger exposure:** enabling Tailscale HTTPS publishes your host's FQDN (`mender-host.tailXXXX.ts.net`) to the public Certificate Transparency log. Access is still gated by the tailnet; only the name is public. Use a randomized tailnet name if that matters.
- **Client version naming is genuinely confusing:** the package is `mender-client4` but installs client **5.0.3**; the "4" refers to the post-4.0 split architecture generation, not the version number.
- **WiFi dongle driver is out-of-tree and board/kernel-specific (2-04b).** It is not a mainline or DKMS-managed driver — a kernel rebuild or board reflash silently drops WiFi back to a non-functional mass-storage device unless the driver, udev rule, and mode-switch setup are re-applied. Treat it as part of the board image, not a one-time setup step.
- **Wi-Fi on board-01:** the data path works with the RX patch. Only a physical VBUS cycle clears the `-110 err_lmac_reqs` init wedge, so unattended recovery is not guaranteed (section 4.2).
