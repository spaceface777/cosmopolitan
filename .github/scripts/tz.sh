#!/bin/sh
# tz.sh OUT.tar: makes the time zone files that the build embeds and that git doesn't hold
# (usr/share/zoneinfo, third_party/tz/zoneinfo.mk and zoneinfo.inc) from the pinned IANA
# release, as cosmocc-build does, and packs them into OUT.tar. Unpack it in the tree.
set -eu
V=2026f
CODE=5a18da01393679ef2559214dc687563f7f3d05691f6f58b7fbc0166f3e796cd6
DATA=01b4a91cec5167ed48c11e8ab78f2048cead78ce94b0cafcad0ae8c5a3044d3d
OUT=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
S=$(cd "$(dirname "$0")" && pwd)
T=$(mktemp -d)
cd "$T"
curl -fsSL -o code.tgz "https://data.iana.org/time-zones/releases/tzcode$V.tar.gz"
curl -fsSL -o data.tgz "https://data.iana.org/time-zones/releases/tzdata$V.tar.gz"
printf '%s  code.tgz\n%s  data.tgz\n' $CODE $DATA | sha256sum -c -
mkdir tz
tar -C tz -xzf code.tgz
tar -C tz -xzf data.tgz
make -C tz CC=cc CFLAGS=-Os CPPFLAGS= LDFLAGS= zic
(cd tz && ./zic -b slim -d out africa antarctica asia australasia europe northamerica \
  southamerica etcetera backward factory)
mkdir -p o/usr/share o/third_party/tz
cp -RL tz/out o/usr/share/zoneinfo  # links as files: zip entries can't link
{ echo usr/share/zoneinfo/
  (cd o && find usr/share/zoneinfo -mindepth 1 \( -type d -printf '%p/\n' -o -printf '%p\n' \)) |
    LC_ALL=C sort
} >list
{ echo 'LIBC_TIME_ZONEINFOS := \'
  sed -e 's/^/\t/' -e '$!s/$/ \\/' list
} >o/third_party/tz/zoneinfo.mk
sed 's/.*/__static_yoink("&");/' list >o/third_party/tz/zoneinfo.inc
bash "$S/toolchain.sh" o/o/toolchain  # o/toolchain in the tree, for cosmocc.sh
tar -C o -cf "$OUT" usr third_party o
