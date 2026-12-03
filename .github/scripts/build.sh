#!/bin/sh
# build.sh ARCH: on Linux on an ARCH machine (the build runs tools it just built), in the
# tree, with the time zone files unpacked (tz.sh), builds the ARCH test suite without running
# it, packs the thin set (pack.sh thin ARCH), and puts what the fat set needs into
# o/ci/dbg-ARCH.tar (pack.sh fat), and the tree's make and build tools into o/ci/boot-ARCH.tar
# for selfhost.sh. Make output goes to o/ci/build-ARCH.log. CI_TESTS=REGEX keeps only the
# matching tests.
set -eu
ARCH=$1
. .github/scripts/cosmocc.sh
mkdir -p o/ci
fixupobj_stage
list_tests | grep -E "${CI_TESTS:-.}" >o/ci/$ARCH.runs
echo "$ARCH: $(wc -l <o/ci/$ARCH.runs) tests"
t="o/$ARCH/ape/ape.elf o/$ARCH/tool/net/redbean o/$ARCH/tool/net/redbean.dbg"
t="$t o/$ARCH/tool/build/apelink $(boot_targets | tr '\n' ' ')"
[ $ARCH = aarch64 ] && t="$t o/aarch64/ape/ape-arm64.exe"
t="$t $(grep -v '\.lua\.runs$' o/ci/$ARCH.runs | sed 's/\.runs$//; p; s/$/.dbg/' | tr '\n' ' ')"
if ! cosmo -k $t >o/ci/build-$ARCH.log 2>&1; then
  grep -E 'exited with|Error [0-9]|error:' o/ci/build-$ARCH.log | head -50
  tail -40 o/ci/build-$ARCH.log
  exit 1
fi
sh .github/scripts/pack.sh thin $ARCH
boot_tools o/ci/boot/bin
tar -cf o/ci/boot-$ARCH.tar -C o/ci boot
f="o/ci/$ARCH.runs o/$ARCH/ape/ape.elf o/$ARCH/tool/net/redbean.dbg"
f="$f o/$ARCH/tool/build/apelink"
[ $ARCH = aarch64 ] && f="$f o/aarch64/ape/ape-arm64.exe"
tar -cf o/ci/dbg-$ARCH.tar $f $(grep -v '\.lua\.runs$' o/ci/$ARCH.runs | sed 's/\.runs$/.dbg/')
