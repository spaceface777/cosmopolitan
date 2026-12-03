#!/bin/sh
# upgrade.sh <gcc>: replaces the GCC intrinsic headers here with those of the GCC installed at
# <gcc> (a cosmocc directory), which must be the GCC that builds this tree
set -eu
python3 third_party/gcc-intrinsics.py third_party/aarch64 "$1"/lib/gcc/aarch64-linux-cosmo/*/include
