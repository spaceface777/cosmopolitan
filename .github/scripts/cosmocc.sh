# . cosmocc.sh: sourced by build.sh and selfhost.sh. Fetches cosmocc 4.0.2, whose GCC
# builds the libc as in cosmocc-build, into $BOOT, and defines cosmo, which runs this
# tree's build with it for $ARCH like cosmocc-build's lib.sh: cosmo [make args...]
BOOT=${BOOT:-$HOME/cosmocc-4.0.2}
if [ ! -x "$BOOT/bin/make" ]; then
  mkdir -p "$BOOT"
  curl -fsSL -o "$BOOT.zip" https://github.com/jart/cosmopolitan/releases/download/4.0.2/cosmocc-4.0.2.zip
  if command -v sha256sum >/dev/null; then s=sha256sum; else s="shasum -a 256"; fi
  echo "85b8c37a406d862e656ad4ec14be9f6ce474c1b436b9615e91a55208aced3f44  $BOOT.zip" | $s -c -
  if command -v unzip >/dev/null; then
    unzip -q -d "$BOOT" "$BOOT.zip"
  else  # git bash on windows: its bsdtar reads zip files
    (cd "$BOOT" && /c/Windows/System32/tar.exe -xf "$(cygpath -w "$BOOT.zip")")
  fi
  rm -f "$BOOT.zip"
fi
NPROC=${NPROC:-$(getconf _NPROCESSORS_ONLN 2>/dev/null || nproc)}
cosmo() {
  env -u CFLAGS -u CXXFLAGS -u CPPFLAGS -u LDFLAGS V=0 "$BOOT/bin/make" -j"$NPROC" \
    COSMOCC="$BOOT" TOOLCHAIN="$BOOT/bin/$ARCH-linux-cosmo-" CONFIG_TARGET_ARCH= \
    CCFLAGS=-Wno-error FIXUPOBJ="$BOOT/bin/fixupobj" m=$ARCH "$@"
}
# the .runs targets of o/$ARCH/test, from a dry run, since some tests have their own rules
list_tests() {
  cosmo -nB o/$ARCH/test 2>/dev/null | grep -oE "o/$ARCH/test/[^ ]+\.runs" | LC_ALL=C sort -u
}
