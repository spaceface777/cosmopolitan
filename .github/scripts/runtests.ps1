# runtests.ps1 DIR [TIMEOUT]: the Windows version of runtests.sh. Runs every test that
# pack.sh put in DIR, one at a time in DIR\work, with HELLO=THERE: NAME.com, and
# lua-NAME as "net-redbean.com -i lua\NAME.lua". Writes DIR\results.txt ("NAME rc=N
# secs=S", rc=TIMEOUT if killed after TIMEOUT seconds, default 120), copies the logs of
# failed tests to DIR\failed, and exits 1 if any test failed. A test that pack.sh
# couldn't pack (NAME.packerr) gets rc=NOTPACKED.
param([string]$Dir, [int]$Timeout = 120)
$Dir = (Resolve-Path $Dir).Path
$work = Join-Path $Dir work; $logs = Join-Path $Dir logs; $failed = Join-Path $Dir failed
New-Item -Force -ItemType Directory $work, $logs, $failed | Out-Null
$res = Join-Path $Dir results.txt
Remove-Item -Force -ErrorAction SilentlyContinue $res
$env:HELLO = "THERE"
# tests use /tmp, which is C:\tmp to cosmo, and nothing else makes it
New-Item -Force -ItemType Directory C:\tmp | Out-Null
function Stop($p) {
  try { $p.Kill($true) } catch { $p.Kill() }  # the process tree, where .NET can
}
function Run($n, $exe, $argv) {
  $log = Join-Path $logs "$n.log"
  $sw = [Diagnostics.Stopwatch]::StartNew()
  $a = @{ FilePath = $exe; WorkingDirectory = $work; NoNewWindow = $true; PassThru = $true
          RedirectStandardOutput = $log; RedirectStandardError = "$log.err" }
  if ($argv) { $a.ArgumentList = $argv }
  $p = Start-Process @a
  $null = $p.Handle  # otherwise ExitCode is empty
  if ($p.WaitForExit($Timeout * 1000)) { $rc = $p.ExitCode } else { Stop($p); $rc = 'TIMEOUT' }
  "{0} rc={1} secs={2:N1}" -f $n, $rc, $sw.Elapsed.TotalSeconds | Add-Content $res
  if ("$rc" -ne "0") { Copy-Item $log, "$log.err" $failed }
}
foreach ($n in Get-Content (Join-Path $Dir tests.txt)) {
  $packerr = Join-Path $Dir "$n.packerr"  # see pack.sh
  if (Test-Path $packerr) {
    "$n rc=NOTPACKED secs=0" | Add-Content $res
    Copy-Item $packerr $failed
  } elseif ($n.StartsWith("lua-")) {
    Run $n (Join-Path $Dir net-redbean.com) @("-i", (Join-Path $Dir "lua\$($n.Substring(4)).lua"))
  } else {
    Run $n (Join-Path $Dir "$n.com") $null
  }
}
$all = @(Get-Content $res)
$fail = @($all | Where-Object { $_ -notmatch ' rc=0 ' })
"passed $($all.Count - $fail.Count) of $($all.Count)"
if ($fail.Count) { "failed:"; $fail }
if ($env:GITHUB_STEP_SUMMARY) {
  "passed $($all.Count - $fail.Count) of $($all.Count)" | Add-Content $env:GITHUB_STEP_SUMMARY
  if ($fail.Count) { $("", '```', $fail, '```') | Add-Content $env:GITHUB_STEP_SUMMARY }
}
if ($fail.Count) { exit 1 }
