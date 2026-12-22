# stress.ps1 DIR MINUTES: runs a few tests that rarely fail in a loop, each worker in its own
# directory, and counts the exit codes. After a crash of a test that has few system calls, it
# tries to catch one with --strace. Only for comparing two builds.
param([string]$Dir, [int]$Minutes = 12)
$Dir = (Resolve-Path $Dir).Path
$out = Join-Path (Get-Location).Path stress
New-Item -Force -ItemType Directory $out, C:\tmp | Out-Null
$env:HELLO = "THERE"
$end = (Get-Date).AddMinutes($Minutes)
$jobs = @("net-sqlite_test", "posix-signal_alarm_race_test", "posix-signal_alarm_race_test", "stdio-scandirat_test")
$i = 0
$work = $jobs | ForEach-Object { $i++; [pscustomobject]@{ Test = $_; Id = $i } }
$rows = $work | ForEach-Object -ThrottleLimit 4 -Parallel {
  $t = $_.Test; $id = $_.Id; $out = $using:out; $end = $using:end
  $exe = Join-Path $using:Dir "$t.com"
  $w = Join-Path $out "w$id"; New-Item -Force -ItemType Directory $w | Out-Null
  $saved = 0; $n = 0; $traced = $false; $trace = $false
  while ((Get-Date) -lt $end) {
    $n++
    $log = Join-Path $w "log"
    $a = @{ FilePath = $exe; WorkingDirectory = $w; NoNewWindow = $true; PassThru = $true
            RedirectStandardOutput = $log; RedirectStandardError = "$log.err" }
    if ($trace) { $a.ArgumentList = @("--strace") }
    $p = Start-Process @a
    $null = $p.Handle
    if ($p.WaitForExit(60000)) { $rc = "$($p.ExitCode)" } else { $p.Kill($true); $rc = "TIMEOUT" }
    if ($rc -ne "0") {
      if ($saved -lt 6 -or ($trace -and -not $traced)) {
        $saved++
        $k = if ($trace) { "strace" } else { "log" }
        Get-Content -Tail 150 "$log.err" | Set-Content (Join-Path $out "$t-$id-$n-$k.txt")
      }
      if ($trace) { $traced = $true }
      # after three plain failures, look for one with a trace
      if ($t -like "stdio-*" -and $saved -ge 3 -and -not $traced) { $trace = $true }
      if ($traced) { $trace = $false }
    }
    [pscustomobject]@{ Test = $t; Rc = $rc; Trace = $trace }
  }
}
$rows | Group-Object Test, Rc | Sort-Object Name | ForEach-Object { "{0,6} {1}" -f $_.Count, $_.Name } | Tee-Object (Join-Path $out counts.txt)
Remove-Item -Recurse -Force -ErrorAction SilentlyContinue (Join-Path $out "w*")
exit 0
