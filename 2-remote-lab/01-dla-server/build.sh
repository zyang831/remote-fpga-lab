#!/bin/bash
# Cross-compile dla-server for the DE25-Nano HPS with the same Yocto SDK and
# prebuilt OpenVINO/OpenCV that built dla_benchmark (RUNBOOK steps 10-12).
set -eu
cd "$(dirname "$0")/../.."
. ./lab.env
RT=${RT:-$DLA_RUNTIME}
# live.jpg encoder: the board's OpenCV has no JPEG codec and the 1-03a rootfs has no
# libjpeg, so take Ubuntu 22.04's arm64 libjpeg.so.8 from its .deb (pinned, checked).
JPEG=$REPO_ROOT/build/runtime-libs/libjpeg.so.8
if [ ! -f "$JPEG" ]; then
    DEB=libjpeg-turbo8_2.1.2-0ubuntu1_arm64.deb
    T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
    curl -fsSL -o "$T/$DEB" "http://ports.ubuntu.com/pool/main/libj/libjpeg-turbo/$DEB"
    echo "1c47447261097e6a2105f4ae6f0bf2c7b1e8c6b8209c8ea40286c69c20f43818  $T/$DEB" | sha256sum -c --quiet
    dpkg-deb -x "$T/$DEB" "$T/x"
    mkdir -p "$(dirname "$JPEG")"
    cp -L "$T/x/usr/lib/aarch64-linux-gnu/libjpeg.so.8" "$JPEG"
fi
cd 2-remote-lab/01-dla-server
export PATH=$RT/.cmake_venv/bin:$PATH
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=$RT/embedded_arm_sdk/cmake/embedded.arm.cmake \
  -DOpenVINO_DIR=$RT/hps_packages/armcpu_package/runtime/cmake \
  -DOpenCV_DIR=$RT/hps_packages/armcpu_package/opencv/lib/cmake/opencv4 \
  -DDLA_PLUGIN_INC=$AI_SUITE_ROOT/dla/dla_plugin/inc \
  -DJPEG_LIB=$JPEG
cmake --build build
ls -l build/dla-server
