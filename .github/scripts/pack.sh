#!/bin/sh
# pack.sh thin ARCH | fat: packs test sets for runtests.sh/.ps1. thin ARCH, after build.sh
# ARCH: o/ci/thin-ARCH. fat, with both dbg-ARCH.tar from build.sh unpacked, on an x86-64
# machine (it runs the x86-64 apelink): o/ci/fat. Each set is DIR and DIR.tar: NAME.com for
# every test (NAME is DIR-TEST, e.g. calls-open_test, as in the Windows port's runs),
# net-redbean.com, lua/ with the Lua tests, and tests.txt. The thin x86-64 programs are the
# build's own APEs. The thin AArch64 ones get the macOS loader (ape-m1.c) and the Windows
# ARM64 one (apelink -W), and the fat ones both programs and every loader. Tests that list
# /zip skip the symbol tables and .ape/ that apelink adds. apelink copies the zip assets of
# the .dbg itself; zipcopy mustn't run after it, since it would replace the zip and drop the
# loader that -W stores in a fat APE. Tests embed the programs they run under /zip/ARCH/ (TESTLIB_ZIP), so both
# builds' copies fit in a fat APE. A test whose builds still embed different files at the
# same path can't be fat: it stays in the fat tests.txt without a .com, with apelink's
# message in NAME.packerr, and the runners report rc=NOTPACKED.
set -eu
O=o/ci
name() {
  t=${1#o/*/}
  echo "$(basename "$(dirname "$t")")-$(basename "$t")"
}
tests() {  # tests ARCH: the test binaries (without o/ARCH/ and .runs)
  grep -v '\.lua\.runs$' $O/$1.runs | sed "s|^o/$1/||; s|\.runs\$||"
}
lua() {  # lua ARCH DIR: copies the Lua tests into DIR/lua
  grep '\.lua\.runs$' $O/$1.runs | sed "s|^o/$1/||; s|\.runs\$||" | while read f; do
    cp "$f" "$2/lua/"
  done
}
finish() {  # finish SET: checks names, lists the Lua tests, makes SET.tar
  d=$(LC_ALL=C sort $O/$1/tests.txt | uniq -d)
  [ -z "$d" ] || { echo "pack: duplicate names in $1: $d" >&2; exit 1; }
  for f in $O/$1/lua/*.lua; do
    [ -f "$f" ] && echo "lua-$(basename "$f" .lua)"
  done >>$O/$1/tests.txt
  echo "$1: $(wc -l <$O/$1/tests.txt) tests"
  tar -C $O -cf $O/$1.tar $1
}
case $1 in
  thin)
    a=$2 v=thin-$2
    rm -rf $O/$v
    mkdir -p $O/$v/lua
    : >$O/$v/tests.txt
    lua $a $O/$v
    APELINK=o/$a/tool/build/apelink
    LARM="-l o/aarch64/ape/ape.elf -M ape/ape-m1.c -W o/aarch64/ape/ape-arm64.exe"
    pack1() {  # pack1 NAME DBG
      if [ $a = x86_64 ]; then
        cp "${2%.dbg}" $O/$v/$1.com
      else
        $APELINK $LARM -o $O/$v/$1.com "$2"
      fi
    }
    tests $a | while read t; do
      n=$(name "$t")
      pack1 "$n" o/$a/$t.dbg
      echo "$n" >>$O/$v/tests.txt
    done
    pack1 net-redbean o/$a/tool/net/redbean.dbg
    finish $v
    ;;
  fat)
    v=fat
    rm -rf $O/$v
    mkdir -p $O/$v/lua
    : >$O/$v/tests.txt
    lua x86_64 $O/$v
    APELINK=o/x86_64/tool/build/apelink
    L="-l o/x86_64/ape/ape.elf -l o/aarch64/ape/ape.elf -M ape/ape-m1.c"
    L="$L -W o/aarch64/ape/ape-arm64.exe"
    pack1() {  # pack1 NAME X86_DBG ARM_DBG
      if $APELINK $L -o $O/$v/$1.com "$2" "$3" 2>$O/$v/$1.packerr; then
        rm -f $O/$v/$1.packerr
      else
        rm -f $O/$v/$1.com
        echo "pack: $1 can't be fat: $(cat $O/$v/$1.packerr)" >&2
      fi
    }
    tests x86_64 | LC_ALL=C sort >$O/fat.x86
    tests aarch64 | LC_ALL=C sort >$O/fat.arm
    LC_ALL=C comm -12 $O/fat.x86 $O/fat.arm | while read t; do
      n=$(name "$t")
      pack1 "$n" o/x86_64/$t.dbg o/aarch64/$t.dbg
      echo "$n" >>$O/$v/tests.txt
    done
    pack1 net-redbean o/x86_64/tool/net/redbean.dbg o/aarch64/tool/net/redbean.dbg
    finish $v
    ;;
  *)
    echo "usage: pack.sh thin ARCH | fat" >&2
    exit 2
    ;;
esac
