# stress.ps1 MINUTES: runs the tree's make in three copies of the tree, and the x86-64
# pending_signal_execve_test in two loops. When one hangs, writes down what each thread of its
# processes is doing: registers and the addresses of our code on its stack. Only for debugging.
param([int]$Minutes = 8)
$root = (Get-Location).Path
$out = Join-Path $root stress
New-Item -Force -ItemType Directory $out, C:\tmp | Out-Null
$src = @'
using System; using System.Text; using System.Runtime.InteropServices;
public static class Dump {
  [DllImport("kernel32")] static extern IntPtr OpenThread(uint a, bool i, int id);
  [DllImport("kernel32")] static extern IntPtr OpenProcess(uint a, bool i, int id);
  [DllImport("kernel32")] static extern uint SuspendThread(IntPtr h);
  [DllImport("kernel32")] static extern uint ResumeThread(IntPtr h);
  [DllImport("kernel32")] static extern bool CloseHandle(IntPtr h);
  [DllImport("kernel32")] static extern bool GetThreadContext(IntPtr h, IntPtr c);
  [DllImport("kernel32")] static extern bool ReadProcessMemory(IntPtr p, IntPtr a, byte[] b, IntPtr n, out IntPtr got);
  public static string Thread(int pid, int tid) {
    var s = new StringBuilder();
    IntPtr p = OpenProcess(0x0410, false, pid), t = OpenThread(0x004A, false, tid);
    if (p == IntPtr.Zero || t == IntPtr.Zero) return "  cannot open";
    IntPtr raw = Marshal.AllocHGlobal(1232 + 16);
    IntPtr c = new IntPtr((raw.ToInt64() + 15) & -16L);
    for (int i = 0; i < 1232; i += 8) Marshal.WriteInt64(c, i, 0);
    Marshal.WriteInt32(c, 0x30, 0x10000B);
    SuspendThread(t);
    if (GetThreadContext(t, c)) {
      long rip = Marshal.ReadInt64(c, 0xF8), rsp = Marshal.ReadInt64(c, 0x98), rbp = Marshal.ReadInt64(c, 0xA0);
      s.AppendFormat("  rip {0:x} rsp {1:x} rbp {2:x}\n  stack", rip, rsp, rbp);
      var b = new byte[4096]; IntPtr got; int n = 0;
      for (long a = rsp; a < rsp + 32768 && n < 60; a = (a + 4096) & -4096L) {
        int want = (int)(((a + 4096) & -4096L) - a);
        if (!ReadProcessMemory(p, new IntPtr(a), b, new IntPtr(want), out got)) break;
        for (int i = 0; i + 8 <= want && n < 60; i += 8) {
          long v = BitConverter.ToInt64(b, i);
          if (v >= 0x4200000 && v < 0x4500000) { s.AppendFormat(" {0:x}", v); n++; }
        }
      }
      s.Append("\n");
    }
    ResumeThread(t); CloseHandle(t); CloseHandle(p); Marshal.FreeHGlobal(raw);
    return s.ToString();
  }
}
'@
Set-Content (Join-Path $out dump.cs) $src
$end = (Get-Date).AddMinutes($Minutes)
$x = Join-Path $root "o\ci\thin-x86_64"
$work = @(1, 2, 3 | ForEach-Object { [pscustomobject]@{ Name = "make$_"; Exe = "$root\t$_\o\ci\boot\bin\make.com"; Dir = "$root\t$_"; Secs = 90 } })
$work += @(1, 2 | ForEach-Object { [pscustomobject]@{ Name = "pending$_"; Exe = "$x\posix-pending_signal_execve_test.com"; Dir = ""; Secs = 15 } })
$makeargs = @("-j4", "-n", "-k", "COSMOCC=o/none", "BOOTSTRAP=o/ci/boot/bin",
  "TOOLCHAIN=o/none/x86_64-linux-cosmo-", "CONFIG_TARGET_ARCH=", "FIXUPOBJ=o/ci/boot/bin/fixupobj",
  "MKDEPS=o/ci/boot/bin/mkdeps", "ELF2PE=o/ci/boot/bin/elf2pe", "TLSCC=", "EMULATE=", "m=x86_64",
  "SHELL=o/ci/boot/bin/cocmd", "o/x86_64/libc/intrin/sig.o")
$rows = $work | ForEach-Object -ThrottleLimit 5 -Parallel {
  $t = $_.Name; $out = $using:out; $end = $using:end
  try { Add-Type -TypeDefinition (Get-Content -Raw (Join-Path $out dump.cs)) } catch {}
  $w = Join-Path $out "w-$t"; New-Item -Force -ItemType Directory $w | Out-Null
  $saved = 0; $n = 0
  while ((Get-Date) -lt $end) {
    $n++
    $log = Join-Path $w "log"
    $a = @{ FilePath = $_.Exe; WorkingDirectory = $w; NoNewWindow = $true; PassThru = $true
            RedirectStandardOutput = $log; RedirectStandardError = "$log.err" }
    if ($_.Dir) {
      $a.WorkingDirectory = $_.Dir
      $a.ArgumentList = $using:makeargs
      Remove-Item -Force -ErrorAction SilentlyContinue "$($_.Dir)\o\x86_64\depend"
    }
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $p = Start-Process @a
    $null = $p.Handle  # otherwise ExitCode is empty
    $dump = @()
    if ($p.WaitForExit($_.Secs * 1000)) { $rc = "$($p.ExitCode)" } else {
      $rc = "TIMEOUT"
      $all = Get-CimInstance Win32_Process
      $ids = @($p.Id)
      for ($i = 0; $i -lt 6; $i++) { $ids = @($ids + @($all | Where-Object { $ids -contains $_.ParentProcessId } | ForEach-Object { [int]$_.ProcessId }) | Select-Object -Unique) }
      foreach ($round in 1, 2) {
        foreach ($id in $ids) {
          $q = Get-Process -Id $id -ErrorAction SilentlyContinue
          if (-not $q) { $dump += "process $id is gone"; continue }
          $ci = $all | Where-Object { $_.ProcessId -eq $id }
          $cl = "$($ci.CommandLine)"
          $dump += "round $round process $id parent $($ci.ParentProcessId) cpu $($q.TotalProcessorTime.TotalSeconds) handles $($q.HandleCount) $($cl.Substring(0, [Math]::Min(150, $cl.Length)))"
          foreach ($th in $q.Threads) {
            $dump += " thread $($th.Id) $($th.ThreadState) $(if ($th.ThreadState -eq 'Wait') { $th.WaitReason }) prio $($th.CurrentPriority) cpu $($th.TotalProcessorTime.TotalSeconds)"
            $dump += [Dump]::Thread($id, $th.Id)
          }
        }
        Start-Sleep 1
      }
      $p.Kill($true)
    }
    $secs = [Math]::Round($sw.Elapsed.TotalSeconds, 1)
    if ($rc -ne "0" -and $saved -lt 8) {
      $saved++
      $f = Join-Path $out "$t-$n.txt"
      "rc=$rc secs=$secs" | Set-Content $f
      Get-Content -Tail 10 $log -ErrorAction SilentlyContinue | Add-Content $f
      Get-Content -Tail 60 "$log.err" -ErrorAction SilentlyContinue | Add-Content $f
      $dump | Add-Content $f
    }
    [pscustomobject]@{ Name = $t; Rc = $rc; Secs = $secs }
  }
}
$rows | Group-Object Name, Rc | Sort-Object Name | ForEach-Object {
  $m = $_.Group | Measure-Object Secs -Average -Maximum
  "{0,6} {1}  secs avg {2:N1} max {3:N1}" -f $_.Count, $_.Name, $m.Average, $m.Maximum } |
  Tee-Object (Join-Path $out counts.txt)
Remove-Item -Recurse -Force -ErrorAction SilentlyContinue (Join-Path $out "w-*")
exit 0
