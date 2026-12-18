# Build the Yocto SDK (cross-compile toolchain)

This guide builds the Yocto Poky SDK that cross-compiles the CoreDLA runtime and the inference server for the board. It is the first half of REPLICATION step 2. [1-02b-runtime-build](1-02b-runtime-build.md) uses its output.

**What you get:** the SDK installer `poky-glibc-x86_64-coredla-image-armv8-2a-agilex5_mk_a5e065bb32aes1-toolchain-5.1.4.sh` (about 200 MB).

**Time:** several hours, mostly unattended. The first parse and the toolchain build are slow.

**Why this machine:** the build reuses Altera's Yocto layer and its existing machine `agilex5_mk_a5e065bb32aes1` only for the SDK. The silicon is the same Agilex 5, and the toolchain does not depend on the board, so you do not need a DE25-Nano machine port. The SD image itself does not come from Yocto (see [1-03a-sdcard-image-guide](1-03a-sdcard-image-guide.md)).

## Before you start

- Lab PC with Ubuntu 24.04 and Docker. We used Ubuntu 24.04.4 with kernel 6.17.0-1032-oem.
- FPGA AI Suite 2025.3.1 installed at `/opt/altera/fpga_ai_suite_2025.3.1`.
- The workspace variable, used in every step:

  ```bash
  TOP=/home/<user>/coredla_work/de25_nano_bringup
  ```

- Host tools. Without them the first run fails with `bb.fatal: required tools (HOSTTOOLS) appear unavailable in PATH`:

  ```bash
  sudo apt-get install -y gawk chrpath liblz4-tool
  ```

## Step 1: start an Ubuntu 22.04 container

Do not build on the Ubuntu 24.04 host. Its glibc 2.39 breaks `pseudo` 1.9.0+git, which this Poky 5.1.4 ("styhead") checkout pins. Every `do_package` task then fails with:

```
got *at() syscall for unknown directory, fd 4
unknown base path for fd 4, path bin
tar: ./usr/bin: Cannot mkdir: Bad address
```

The bundled `glibc238.patch` fixes a different `strtol` problem, and patching the recipe does not help. Build inside an Ubuntu 22.04 container (glibc 2.35). Start it detached with a name, and mount `$TOP` at the same path, so every `$TOP` path below means the same inside and outside:

```bash
docker run -d --name yocto-sdk \
  -v /opt/altera:/opt/altera:ro \
  -v $TOP:$TOP -e TOP=$TOP \
  ubuntu:22.04 sleep infinity
docker exec -it yocto-sdk bash
# inside container, as root:
apt-get update && apt-get install -y gawk wget git diffstat unzip texinfo \
  gcc build-essential chrpath socat cpio python3 python3-pip python3-pexpect \
  xz-utils debianutils iputils-ping python3-git python3-jinja2 python3-subunit \
  zstd liblz4-tool file locales
apt-get install -y --allow-downgrades tar=1.34+dfsg-1build3
apt-mark hold tar
```

**Pin `tar` to the 22.04 release version.** Ubuntu's 2026 security update of jammy's `tar` (`1.34+dfsg-1ubuntu0.1.22.04.4` and later, CVE-2025-45582) extracts with `openat2(RESOLVE_BENEATH)`. `pseudo` 1.9.0 does not intercept `openat2`, so every `do_package` fails with the same `got *at() syscall for unknown directory` error as on the host. The release version `1.34+dfsg-1build3` does not use `openat2`. The `apt-mark hold` keeps a later `apt-get upgrade` from undoing the pin. Check with `tar --version` (1.34) and `apt-cache policy tar`. The Ubuntu 24.04 host's `tar` probably has the same problem, so pinning is needed on a host build too.

When the build is done, remove the container with `docker rm -f yocto-sdk`. The build tree stays on the host under `$TOP`.

If an earlier attempt on the host already filled `build/tmp`, `build/cache` or `build/sstate-cache`, delete them first. Reusing glibc 2.39 sstate inside the 2.35 container can give native binaries with the wrong ABI and silent task failures:

```bash
rm -rf $TOP/yocto_sdk_build/build/{tmp,cache,sstate-cache,bitbake-cookerdaemon.log}
```

## Step 2: create a non-root build user

bitbake refuses to run as root:

```
ERROR: OE-core's config sanity checker detected a potential misconfiguration.
    Do not use Bitbake as root.
```

Create a user with the same UID as your host user (`id -u` on the host; 1000 below), so the bind-mounted files keep the right owner on the host:

```bash
useradd -m -u 1000 -s /bin/bash builder
mkdir -p $TOP/yocto_sdk_build/layers $TOP/yocto_sdk_build/build
chown -R 1000:1000 $TOP/yocto_sdk_build
```

## Step 3: fix git ownership and the locale

1. Trust the bind-mounted layers. Git config is per user, so run it as `builder`. Without this, git stops with `fatal: detected dubious ownership in repository at '.../layers/poky'`:

   ```bash
   su builder -c "git config --global --add safe.directory $TOP/yocto_sdk_build/layers/poky"
   su builder -c "git config --global --add safe.directory $TOP/yocto_sdk_build/layers/meta-intel-fpga"
   ```

2. Generate a UTF-8 locale, as root (`locales` is in the step 1 package list):

   ```bash
   locale-gen en_US.UTF-8
   ```

   The build command in step 4 sets `LANG` and `LC_ALL` itself.

   A fresh `ubuntu:22.04` has no locales. bitbake then prints one warning (`Please make sure locale 'en_US.UTF-8' is available on your system`) and exits 1 with no other output. Python falls back to ASCII, and a `UnicodeEncodeError` while printing its own traceback kills it.

## Step 4: launch the build detached

Do not paste a multi-line block such as `su - builder` plus the build command into an interactive shell. The terminal can close stdin under bitbake about 0.3 s after launch. `bitbake-cookerdaemon.log` then shows `buildTargets` followed by the client disconnecting ("No timeout, exiting"), and `tmp/` is never created. This looks like the locale failure in step 3. Tell them apart by that `buildTargets` / `Disconnecting Client` pair.

Launch it detached:

```bash
docker exec -d -u builder yocto-sdk bash -c "
  export LANG=en_US.UTF-8 LC_ALL=en_US.UTF-8
  cd /opt/altera/fpga_ai_suite_2025.3.1/dla/hps/ed4/yocto
  ./run-build.sh -s -b $TOP/yocto_sdk_build agilex5_mk_a5e065bb32aes1 \
    > /home/builder/sdk_build.log 2>&1
"
```

Run this on the host: `$TOP` is expanded there, and the container sees the same path.

Check that the build runs, not only that the shell returned:

```bash
docker exec yocto-sdk ps aux | grep bitbake-server | grep -v grep
docker exec -u builder yocto-sdk tail -f /home/builder/sdk_build.log
```

**If `do_fetch` fails:** the first build downloads thousands of upstream sources, and on a slow or filtered network a few fetches time out (ours: 4 of 7274 tasks). Run the same `docker exec` command again; bitbake keeps what it already has and retries only the failures. If one source keeps failing, look up its URL in the log and check it from the host.

Outside Docker, keep the build alive after you close the terminal with `setsid nohup ./run-build.sh ... > log 2>&1 < /dev/null & disown`.

**If it hangs instead of failing:** read `build/bitbake-cookerdaemon.log` for the real traceback. `bitbake-layers` can keep retrying a dead server instead of reporting the error. Kill it, run `rm build/bitbake.lock build/bitbake.sock`, fix the cause and start again.

## Step 5: confirm success

```bash
ls -la $TOP/yocto_sdk_build/build/tmp/deploy/sdk/*.sh
```

The build succeeded if `poky-glibc-x86_64-coredla-image-armv8-2a-agilex5_mk_a5e065bb32aes1-toolchain-5.1.4.sh` (about 200 MB) is there. Its presence shows that `do_populate_sdk` finished, and that every recipe, `nativesdk-pseudo` included, passed `do_package`.

## Step 6: hand the SDK to the runtime build

Copy the installer into `runtime/` (`/home/<user>/coredla_work/runtime`, made in [1-01](1-01-fabric-coredla-runbook.md) Phase 3 step 8). Then let `build_hpspackages.sh` run `scripts/hps/setup_toolchain.sh` itself ([1-02b-runtime-build](1-02b-runtime-build.md) step 2).

Do not run `poky-*.sh -d embedded_arm_sdk` by hand. It skips `embedded_arm_sdk/cmake/embedded.arm.cmake`, which `build_hpspackages.sh` and `build_runtime.sh` need through `TOOLCHAIN_FILE`. If you already installed it by hand and that file is missing, create it:

```bash
runtime/scripts/hps/create_toolchain_file.sh embedded_arm_sdk
```

## Host builds only: let bitbake use user namespaces (AppArmor)

The container build of steps 1-6 does not need this: it ran to the end without it. Use it only if you run bitbake on an Ubuntu 24.04 host. Ubuntu 24.04 sets `kernel.apparmor_restrict_unprivileged_userns=1`, which blocks the user namespaces that bitbake needs. Do not disable the restriction for the whole system. Give the exemption to a dedicated copy of python3 instead.

1. Copy the interpreter:

   ```bash
   mkdir -p $TOP/yocto_sdk_build/priv-python3
   cp $(readlink -f $(which python3)) $TOP/yocto_sdk_build/priv-python3/python3.12
   ln -sf python3.12 $TOP/yocto_sdk_build/priv-python3/python3
   chmod +x $TOP/yocto_sdk_build/priv-python3/python3.12
   ```

2. Create `/etc/apparmor.d/bitbake-priv-python3`. Replace `<TOP>` with the value of `$TOP`:

   ```
   # /etc/apparmor.d/bitbake-priv-python3
   abi <abi/4.0>,
   include <tunables/global>

   profile bitbake-priv-python3 <TOP>/yocto_sdk_build/priv-python3/python3.12 flags=(unconfined) {
     userns,
   }
   ```

3. Load the profile and put the copy first on `PATH`:

   ```bash
   sudo apparmor_parser -r /etc/apparmor.d/bitbake-priv-python3
   export PATH="$TOP/yocto_sdk_build/priv-python3:$PATH"   # before oe-init-build-env
   ```

This works because bitbake's `bin/bitbake*` scripts start with `#!/usr/bin/env python3`, and `bitbake-worker` and `bitbake-server` start through `subprocess.Popen([sys.executable, ...])`. The first python3 on `PATH` therefore runs the whole build, and the exemption covers only this build.

## Problems in the runtime build that comes next

These show up in [1-02b-runtime-build](1-02b-runtime-build.md), not in the SDK build:

- In a shell that does not persist between commands (for example an automation tool), source the environment script and run the build in the same command, with `&&` or a wrapper script. Separate calls lose the exported variables.
- `COREDLA_ROOT` (from `/opt/altera/fpga_ai_suite_2025.3.1/dla/bin/init_env.sh`) needs `INTEL_OPENVINO_DIR` (from `/opt/intel/openvino_2024/setupvars.sh`), so source OpenVINO first. If you do not, it fails quietly with `cp: cannot stat '/thirdparty/pugixml'`, followed by a confusing gflags CMake error.
- CMake: the host's 3.28.3 is too old for `CMakePresets.json`, which needs 3.31 or later. CMake 4.0 and later reject the old `cmake_minimum_required` pins in `hps_platform/CMakeLists.txt`. Use 3.31.x in a venv: `python3 -m venv runtime/.cmake_venv && .cmake_venv/bin/pip install cmake==3.31.10`, then put it first on `PATH`.
- The ARM ComputeLibrary in the OpenVINO cross-build needs `scons`: `sudo apt-get install -y scons`.
