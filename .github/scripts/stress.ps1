# stress.ps1 MINUTES TREE: runs a few programs that rarely fail in a loop, each worker in its
# own directory, and counts the exit codes. The x86-64 tests are in o/ci/thin-x86_64, the
# AArch64 ones in a/thin-aarch64, and the tree's own make in o/ci/boot/bin, which reads this
# tree's Makefile without running anything. Only for comparing two builds.
param([int]$Minutes = 12, [string]$Tree = "new")
$root = (Get-Location).Path
$out = Join-Path $root stress
New-Item -Force -ItemType Directory $out, C:\tmp | Out-Null
$env:HELLO = "THERE"
$end = (Get-Date).AddMinutes($Minutes)
$x = Join-Path $root "o\ci\thin-x86_64"
$a = Join-Path $root "a\thin-aarch64"
$work = @(
  [pscustomobject]@{ Name = "x-sqlite"; Exe = "$x\net-sqlite_test.com"; Secs = 60 }
  [pscustomobject]@{ Name = "x-alarm"; Exe = "$x\posix-signal_alarm_race_test.com"; Secs = 60 }
  [pscustomobject]@{ Name = "x-scandirat"; Exe = "$x\stdio-scandirat_test.com"; Secs = 60 }
  [pscustomobject]@{ Name = "x-pending"; Exe = "$x\posix-pending_signal_execve_test.com"; Secs = 15 }
  [pscustomobject]@{ Name = "x-setitimer"; Exe = "$x\thread-setitimer_test.com"; Secs = 60 }
  [pscustomobject]@{ Name = "x-make"; Exe = "$root\o\ci\boot\bin\make.com"; Secs = 180 }
)
if (Test-Path $a) {
  $work += [pscustomobject]@{ Name = "a-pending"; Exe = "$a\posix-pending_signal_execve_test.com"; Secs = 15 }
  $work += [pscustomobject]@{ Name = "a-setitimer"; Exe = "$a\thread-setitimer_test.com"; Secs = 60 }
}
$makeargs = @("-j4", "-n", "-k", "COSMOCC=o/none", "BOOTSTRAP=o/ci/boot/bin",
  "TOOLCHAIN=o/none/x86_64-linux-cosmo-", "CONFIG_TARGET_ARCH=", "FIXUPOBJ=o/ci/boot/bin/fixupobj",
  "MKDEPS=o/ci/boot/bin/mkdeps", "ELF2PE=o/ci/boot/bin/elf2pe", "TLSCC=", "EMULATE=", "m=x86_64")
if ($Tree -eq "new") { $makeargs += "SHELL=o/ci/boot/bin/cocmd" }
$makeargs += "o/x86_64/libc/intrin/sig.o"
$rows = $work | ForEach-Object -ThrottleLimit 8 -Parallel {
  $t = $_.Name; $out = $using:out; $end = $using:end
  $w = Join-Path $out "w-$t"; New-Item -Force -ItemType Directory $w | Out-Null
  $saved = 0; $n = 0
  while ((Get-Date) -lt $end) {
    $n++
    $log = Join-Path $w "log"
    $p = @{ FilePath = $_.Exe; WorkingDirectory = $w; NoNewWindow = $true; PassThru = $true
            RedirectStandardOutput = $log; RedirectStandardError = "$log.err" }
    if ($t -eq "x-make") {
      $p.WorkingDirectory = $using:root
      $p.ArgumentList = $using:makeargs
      # so that make writes it and starts itself again
      Remove-Item -Force -ErrorAction SilentlyContinue "$($using:root)\o\x86_64\depend"
    }
    $p = Start-Process @p
    $null = $p.Handle  # otherwise ExitCode is empty
    if ($p.WaitForExit($_.Secs * 1000)) { $rc = "$($p.ExitCode)" } else { $p.Kill($true); $rc = "TIMEOUT" }
    # make ends with 2, as the compilers aren't there; one such log is enough
    if ($rc -ne "0" -and $saved -lt 12 -and -not ($t -eq "x-make" -and $rc -eq "2" -and $n -gt 1)) {
      $saved++
      $f = Join-Path $out "$t-$n.txt"
      "rc=$rc" | Set-Content $f
      Get-Content -Tail 20 $log -ErrorAction SilentlyContinue | Add-Content $f
      Get-Content -Tail 120 "$log.err" -ErrorAction SilentlyContinue | Add-Content $f
    }
    [pscustomobject]@{ Name = $t; Rc = $rc }
  }
}
$rows | Group-Object Name, Rc | Sort-Object Name | ForEach-Object { "{0,6} {1}" -f $_.Count, $_.Name } |
  Tee-Object (Join-Path $out counts.txt)
Get-ChildItem $out -Filter *.txt | Select-String '^@@ (crash|rip|pc|backtrace)' | Select-Object -First 40 | ForEach-Object { $_.Line }
Remove-Item -Recurse -Force -ErrorAction SilentlyContinue (Join-Path $out "w-*")
exit 0
