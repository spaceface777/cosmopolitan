# . cosmocc.sh: sourced by build.sh and selfhost.sh. Installs the pinned cosmocc-build release
# (https://github.com/spaceface777/cosmocc-build), whose GCC builds the libc as that project
# does, into $BOOT, and defines cosmo, which runs this tree's build with it for $ARCH like
# cosmocc-build's lib.sh: cosmo [make args...]. It takes the native gcc archive for this
# machine's CPU, which has the compilers for both targets, and installs it with the release's
# own installer, which also checks that it compiles a program here.
# Its compilers find the thread pointer as tlscc would make them (TLSCC=), and the tests run on
# this machine and not in blink or qemu (EMULATE=).
COSMOCC_RELEASE=2026.12.22-110
BOOT=${BOOT:-$HOME/cosmocc-$COSMOCC_RELEASE}
if [ ! -x "$BOOT/bin/make" ]; then
  # the CPU's archive: on Windows on ARM, Git Bash is an x64 program, and only the system's name
  # tells (MINGW64_NT-10.0-26200-ARM64)
  case $(uname -sm) in
    *-ARM64*|*aarch64|*arm64) a=cosmocc-gcc-arm64.tar.xz ;;
    *) a=cosmocc-gcc-amd64.tar.xz ;;
  esac
  d=$HOME/cosmocc-dl
  mkdir -p "$d"
  for f in $a bsdtar install.sh install.ps1; do
    curl -fsSL --retry 3 -o "$d/$f" \
      "https://github.com/spaceface777/cosmocc-build/releases/download/$COSMOCC_RELEASE/$f"
  done
  if command -v sha256sum >/dev/null; then s=sha256sum; else s="shasum -a 256"; fi
  grep -E " ($a|bsdtar|install\.sh|install\.ps1)\$" >"$d/SHA256SUMS" <<'EOF'
bf0fe64ab09336a11966745d6928dd7f311e72b02a6c04eccdfc0b66f4f61475  cosmocc-gcc-amd64.tar.xz
0a60c7f048ae6e089e3c98957b13456e5420d5a2640825211aa6de72e8b48e3f  cosmocc-gcc-arm64.tar.xz
391092e87ae88530e5a1921eee6334b6c05368a644f41a0d1c881a1eec7340b3  bsdtar
7bd7f66c32cefd5f7137a635e99f5b88669f3d975db1918de5b8cddb73ad873a  install.sh
824bcea4e5767f998d9df6f1c4834d905ec00502fd4828026632895ecd3c6dfe  install.ps1
EOF
  (cd "$d" && $s -c SHA256SUMS) || { echo "cosmocc: checksum mismatch"; exit 1; }
  if [ "$(uname -o 2>/dev/null)" = Msys ]; then
    cp "$d/bsdtar" "$d/bsdtar.exe"
    COSMOCC_DIR=$(cygpath -w "$BOOT") COSMOCC_ARCHIVE=$(cygpath -w "$d/$a") \
      COSMOCC_BSDTAR=$(cygpath -w "$d/bsdtar.exe") \
      powershell -NoProfile -ExecutionPolicy Bypass -File "$(cygpath -w "$d/install.ps1")"
  else
    sh "$d/install.sh" --dir "$BOOT" --archive "$d/$a" --bsdtar "$d/bsdtar" --no-binfmt
  fi || { echo "cosmocc: install failed"; exit 1; }
  rm -f "$d"/*
fi
NPROC=${NPROC:-$(getconf _NPROCESSORS_ONLN 2>/dev/null || nproc)}
cosmo() {
  env -u CFLAGS -u CXXFLAGS -u CPPFLAGS -u LDFLAGS V=0 "$BOOT/bin/make" -j"$NPROC" \
    COSMOCC="$BOOT" TOOLCHAIN="$BOOT/bin/$ARCH-linux-cosmo-" CONFIG_TARGET_ARCH= \
    FIXUPOBJ="$BOOT/bin/fixupobj" TLSCC= EMULATE= m=$ARCH "$@"
}
# the tree's make and the build tools that the Makefile runs from $(BOOTSTRAP), with the names
# it gives them, and those it runs from build/bootstrap: boot_targets lists their targets, and
# boot_tools DIR copies them, once built, into DIR under those names
BOOT_APE="ar cp rm gzip echo chmod touch mkdir package compile"
BOOT_ELF="zipobj zipcopy pecheck objbincopy fixupobj mkdeps elf2pe cocmd"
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
