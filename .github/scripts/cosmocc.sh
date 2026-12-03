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
# $FIXUP: the fixupobj that cosmo runs; cosmocc 4.0.2's unless fixupobj_stage sets the tree's
FIXUP=$BOOT/bin/fixupobj
cosmo() {
  env -u CFLAGS -u CXXFLAGS -u CPPFLAGS -u LDFLAGS V=0 "$BOOT/bin/make" -j"$NPROC" \
    COSMOCC="$BOOT" TOOLCHAIN="$BOOT/bin/$ARCH-linux-cosmo-" CONFIG_TARGET_ARCH= \
    FIXUPOBJ="$FIXUP" m=$ARCH "$@"
}
# fixupobj_stage (Linux): builds the tree's fixupobj with cosmocc 4.0.2's, as cosmocc-build's
# libc.sh does, and makes cosmo run it. 4.0.2's still writes x86-64 ifunc init code into every
# object and hides the IRELATIVE relocations of a linked program, which the libc now applies
# itself: a program that takes a global ifunc's address then calls through an unfilled slot
# once objcopy -O binary drops the hidden relocations (irelative_test, thin x86-64 set). It
# builds in the $ARCH-optlinux mode so that no object it processes stays in o/$ARCH.
fixupobj_stage() {
  cosmo m=$ARCH-optlinux o/$ARCH-optlinux/tool/build/fixupobj >o/ci/fixupobj-$ARCH.log 2>&1 || {
    echo "fixupobj stage failed"; tail -40 o/ci/fixupobj-$ARCH.log; exit 1
  }
  cp o/$ARCH-optlinux/tool/build/fixupobj o/ci/fixupobj
  FIXUP=o/ci/fixupobj
}
# the tree's make and the build tools that the Makefile runs from $(BOOTSTRAP), with the names
# it gives them, and those it runs from build/bootstrap: boot_targets lists their targets, and
# boot_tools DIR copies them, once built, into DIR under those names
BOOT_APE="ar cp rm gzip echo chmod touch mkdir package compile"
BOOT_ELF="zipobj zipcopy pecheck objbincopy fixupobj mkdeps elf2pe"
boot_targets() {
  echo o/$ARCH/third_party/make/make
  for t in $BOOT_APE $BOOT_ELF; do echo o/$ARCH/tool/build/$t; done
}
boot_tools() {
  mkdir -p "$1"
  cp o/$ARCH/third_party/make/make "$1/make"
  for t in $BOOT_APE; do cp o/$ARCH/tool/build/$t "$1/$t.ape"; done
  for t in $BOOT_ELF; do cp o/$ARCH/tool/build/$t "$1/$t"; done
}
# the .runs targets of o/$ARCH/test, from a dry run, since some tests have their own rules
list_tests() {
  cosmo -nB o/$ARCH/test 2>/dev/null | grep -oE "o/$ARCH/test/[^ ]+\.runs" | LC_ALL=C sort -u
}
