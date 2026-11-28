#!/bin/sh
# binfmt.sh: on Linux, turns off the binfmt_misc handlers for files that start with MZ
# (Ubuntu runners send them to Mono), so the kernel refuses APEs and the shell runs them
# as the shell scripts they also are, as on a stock system.
for f in /proc/sys/fs/binfmt_misc/*; do
  [ -f "$f" ] && [ "${f##*/}" != register ] && [ "${f##*/}" != status ] || continue
  if grep -qE '^magic 4d5a' "$f"; then
    echo "binfmt: disabling ${f##*/}"
    echo 0 | sudo tee "$f" >/dev/null
  fi
done
