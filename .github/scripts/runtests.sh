#!/bin/sh
# runtests.sh DIR [TIMEOUT]: on Linux or macOS, runs the tests that pack.sh put in DIR, one
# at a time in DIR/work, with HELLO=THERE as the build sets it: every NAME.com, then every
# lua/NAME.lua as "net-redbean.com -i FILE" like build/rules.mk. Each runs through /bin/sh,
# as a shell runs an APE. Writes DIR/results.txt ("NAME rc=N secs=S", rc=TIMEOUT if killed
# after TIMEOUT seconds, default 120), copies the logs of failed tests to DIR/failed, and
# exits 1 if any test failed. A test that pack.sh couldn't pack (NAME.packerr) gets
# rc=NOTPACKED.
D=$(cd "$1" && pwd)
T=${2:-120}
mkdir -p "$D/work" "$D/logs" "$D/failed"
rm -f "$D/results.txt"
export HELLO=THERE
run() {
  n=$1
  shift
  s=$(perl -MTime::HiRes=time -e 'printf "%.1f", time')
  (cd "$D/work" && perl -e '
    $t = shift; $SIG{ALRM} = sub { kill 9, $p; exit 124 };
    $p = fork; if (!$p) { exec "/bin/sh", @ARGV; exit 127 }
    alarm $t; waitpid $p, 0; exit($? & 127 ? 128 + ($? & 127) : $? >> 8)' "$T" "$@" \
    >"$D/logs/$n.log" 2>"$D/logs/$n.log.err" </dev/null)
  rc=$?
  [ $rc = 124 ] && rc=TIMEOUT
  e=$(perl -MTime::HiRes=time -e 'printf "%.1f", time')
  echo "$n rc=$rc secs=$(perl -e "printf '%.1f', $e - $s")" >>"$D/results.txt"
  [ "$rc" = 0 ] || cp "$D/logs/$n.log" "$D/logs/$n.log.err" "$D/failed/"
}
while read n; do
  if [ -f "$D/$n.packerr" ]; then  # see pack.sh
    echo "$n rc=NOTPACKED secs=0" >>"$D/results.txt"
    cp "$D/$n.packerr" "$D/failed/"
    continue
  fi
  case $n in
    lua-*) run "$n" "$D/net-redbean.com" -i "$D/lua/${n#lua-}.lua" ;;
    *) run "$n" "$D/$n.com" ;;
  esac
done <"$D/tests.txt"
pass=$(grep -c ' rc=0 ' "$D/results.txt")
total=$(wc -l <"$D/results.txt" | tr -d ' ')
fail=$(grep -v ' rc=0 ' "$D/results.txt" || true)
echo "passed $pass of $total"
[ -z "$fail" ] || printf 'failed:\n%s\n' "$fail"
if [ -n "${GITHUB_STEP_SUMMARY:-}" ]; then
  { echo "passed $pass of $total"
    [ -z "$fail" ] || printf '\n```\n%s\n```\n' "$fail"
  } >>"$GITHUB_STEP_SUMMARY"
fi
[ -z "$fail" ]
