#!/bin/sh
# selfhost.sh ARCH: in the tree, with the time zone files unpacked (tz.sh), builds the tree
# for ARCH with cosmocc 4.0.2 on this machine and runs its tests through make, as
# `make o/ARCH/test` does. Make output goes to o/ci/selfhost.log; prints the targets that
# failed and exits 1 if any did.
set -u
ARCH=$1
. .github/scripts/cosmocc.sh
mkdir -p o/ci
cosmo -k o/$ARCH/test >o/ci/selfhost.log 2>&1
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
