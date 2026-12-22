#!/bin/sh
# selfhost.sh ARCH: in the tree, with the time zone files unpacked (tz.sh), builds the tree
# for ARCH on this machine and runs its tests through make, as `make o/ARCH/test` does.
# It builds with the tree's own make and build tools (compile, zipobj, package, ...), so that
# only the compiler (GCC and binutils) comes from the pinned cosmocc release (cosmocc.sh), and
# the tools run with this tree's libc. They come from o/ci/boot-ARCH.tar (build.sh) if it's
# there, or else stage 1 builds them here with the release (log: o/ci/stage1.log). Make output goes to
# o/ci/selfhost.log; prints the targets that failed and exits 1 if any did.
# $SELFHOST_TARGET replaces o/ARCH/test.
set -u
ARCH=$1
. .github/scripts/cosmocc.sh
mkdir -p o/ci
# the tests execve() APEs, and on macOS ELFs, which need the APE loader where the libc
# looks for it, as upstream's CI installs it: make's sandbox hides $HOME, and its TMPDIR
# is relative. macOS on Intel has a read-only /usr/bin, but the libc tries $HOME there
v=$(sed -n 's/^#define APE_VERSION_M[AI][JN]OR *//p' ape/ape.h | paste -sd. -)
case $(uname -s)-$ARCH in
  Linux-x86_64) sudo install -m 755 build/bootstrap/ape.elf /usr/bin/ape ;;
  Linux-aarch64) sudo install -m 755 build/bootstrap/ape.aarch64 /usr/bin/ape ;;
  Darwin-x86_64) install -m 755 build/bootstrap/ape.macho "$HOME/.ape-$v" ;;
  Darwin-aarch64)
    cc -O -o o/ci/ape ape/ape-m1.c &&
      sudo mkdir -p /usr/local/bin && sudo install -m 755 o/ci/ape /usr/local/bin/ape ;;
esac
# Windows (Git Bash): tests use /tmp, which is C:\tmp there, where nothing makes it. Their own
# temporary files go in the user's temporary directory, as in the test job, named as cosmo's
# getcwd() names it (/C/..., which fchdir_test compares). make runs with the backup and restore
# privileges disabled, which Git Bash enables (noprivs.ps1). Git Bash mustn't rewrite /c/...
# arguments into C:/..., which make reads as rules
tmp= run= shell=
if [ "$(uname -o 2>/dev/null)" = Msys ]; then
  mkdir -p /c/tmp
  m=$(cygpath -m "$LOCALAPPDATA")/Temp/selfhost
  tmp=/${m%%:*}${m#*:}
  mkdir -p "$tmp"
  export MSYS_NO_PATHCONV=1
  # Without a console, as here, this tree starts programs detached (creationflags-nt.c). The
  # prebuilt cocmd is older: what it then starts would get a new console, and fails (status 159)
  shell=o/ci/boot/bin/cocmd
  run="powershell -NoProfile -ExecutionPolicy Bypass -File .github/scripts/noprivs.ps1"
fi
# the tree's own make and build tools: from the build job (o/ci/boot-ARCH.tar), built on
# Linux, or else built here with the release (stage 1). Their path is relative, since Git
# Bash turns /d/... arguments into D:/..., and make reads the colon as a rule.
B=o/ci/boot/bin
if [ -f o/ci/boot-$ARCH.tar ]; then
  tar -xf o/ci/boot-$ARCH.tar -C o/ci
elif cosmo $(boot_targets) >o/ci/stage1.log 2>&1; then
  boot_tools "$B"
else
  echo "stage 1 failed"; tail -40 o/ci/stage1.log; exit 1
fi
# the AArch64 build makes ELF programs, which macOS runs with the APE loader; once make runs,
# the libc runs the others with it
[ "$(uname -s)-$ARCH" = Darwin-aarch64 ] && run=/usr/local/bin/ape
env -u CFLAGS -u CXXFLAGS -u CPPFLAGS -u LDFLAGS V=0 $run "$B/make" -j"$NPROC" -k \
  COSMOCC="$BOOT" BOOTSTRAP="$B" TOOLCHAIN="$BOOT/bin/$ARCH-linux-cosmo-" CONFIG_TARGET_ARCH= \
  FIXUPOBJ="$B/fixupobj" MKDEPS="$B/mkdeps" ELF2PE="$B/elf2pe" TLSCC= EMULATE= m=$ARCH \
  ${tmp:+TMPDIR="$tmp"} ${shell:+SHELL="$shell"} ${SELFHOST_TARGET:-o/$ARCH/test} >o/ci/selfhost.log 2>&1
rc=$?
fail=$(grep -oE "\`make MODE=$ARCH [^\`]*\` exited with [0-9]+" o/ci/selfhost.log |
  sed -E 's/^`make MODE=[^ ]+ (-j[0-9]+ )?//; s/` exited with / rc=/' | LC_ALL=C sort -u)
echo "make exited with $rc; $(grep -c '^CHECK ' o/ci/selfhost.log) tests run"
[ -z "$fail" ] || printf 'failed:\n%s\n' "$fail"
if [ -n "${GITHUB_STEP_SUMMARY:-}" ]; then
  { echo "make exited with $rc; $(grep -c '^CHECK ' o/ci/selfhost.log) tests run"
    [ -z "$fail" ] || printf '\n```\n%s\n```\n' "$fail"
  } >>"$GITHUB_STEP_SUMMARY"
fi
[ $rc = 0 ] || tail -40 o/ci/selfhost.log
[ $rc = 0 ] && [ -z "$fail" ]
