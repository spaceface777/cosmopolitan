#!/bin/sh
# Rebuilds the prebuilt Apple Silicon APE loader, build/bootstrap/ape-arm64.macho, from
# ape/ape-m1.c (macOS on Apple Silicon only), and compares it with the checked-in file. With
# --update, replaces the file and build/bootstrap/ape-arm64.macho.sha256, the hash of the
# ape-m1.c that it was built from.
#
#   build/bootstrap/ape-arm64.sh [--update]
#
# The build can't make Mach-O executables for Apple Silicon, which link with libSystem, so
# the x86-64 prologue (ape.S) embeds this file in its universal macOS loader.
set -eu
cd "$(dirname "$0")/../.."
update=false
[ "${1:-}" = --update ] && update=true
[ "$(uname -s)" = Darwin ] && [ "$(uname -m)" = arm64 ] || {
  echo "$0: needs an Apple Silicon Mac" >&2
  exit 1
}
sum=$(shasum -a 256 ape/ape-m1.c | cut -d' ' -f1)
if ! $update && [ "$sum" != "$(cat build/bootstrap/ape-arm64.macho.sha256)" ]; then
  echo "$0: ape/ape-m1.c is not the source of build/bootstrap/ape-arm64.macho; use --update" >&2
  exit 1
fi
# the same file name every time, from its own directory: the output depends on them
t=$(mktemp -d)
trap 'rm -rf "$t"' EXIT
cp ape/ape-m1.c "$t/ape-m1.c"
(cd "$t" && /usr/bin/cc -w -O -mmacosx-version-min=11.0 -o ape-arm64.macho ape-m1.c)
codesign -v "$t/ape-arm64.macho"
if $update; then
  cp "$t/ape-arm64.macho" build/bootstrap/ape-arm64.macho
  echo "$sum" >build/bootstrap/ape-arm64.macho.sha256
  /usr/bin/cc --version | head -1
elif cmp "$t/ape-arm64.macho" build/bootstrap/ape-arm64.macho; then
  echo "build/bootstrap/ape-arm64.macho is reproducible"
else
  echo "$0: the rebuilt loader differs (another compiler version?)" >&2
  exit 1
fi
