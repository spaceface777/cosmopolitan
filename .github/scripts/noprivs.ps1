# noprivs.ps1 PROGRAM ARGS...: runs PROGRAM with SeBackupPrivilege and SeRestorePrivilege
# disabled, and exits with its exit code.
#
# Git Bash (the MSYS2 runtime) enables both privileges in its process token, and every process
# that it starts inherits them. They let an administrator open any file for backup, which
# Windows does on mkdir and rename, and cosmo on open: the tests that check permissions, such as
# mkdir_test (a directory that isn't writable), then fail. The test job runs them from
# PowerShell, where the privileges are disabled; selfhost.sh runs make through this, so that
# its tests run alike.
$ErrorActionPreference = 'Stop'
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class NoPrivs {
  [StructLayout(LayoutKind.Sequential, Pack = 4)]  // TOKEN_PRIVILEGES with one LUID_AND_ATTRIBUTES
  struct TokenPrivilege { public uint Count; public long Luid; public uint Attributes; }
  [DllImport("advapi32.dll", SetLastError = true)]
  static extern bool OpenProcessToken(IntPtr process, uint access, out IntPtr token);
  [DllImport("advapi32.dll", SetLastError = true, CharSet = CharSet.Unicode)]
  static extern bool LookupPrivilegeValue(string system, string name, out long luid);
  [DllImport("advapi32.dll", SetLastError = true)]
  static extern bool AdjustTokenPrivileges(IntPtr token, bool disableAll, ref TokenPrivilege state,
                                           uint length, IntPtr previous, IntPtr returned);
  [DllImport("kernel32.dll")]
  static extern IntPtr GetCurrentProcess();
  public static void Disable(string name) {
    IntPtr token;
    TokenPrivilege p = new TokenPrivilege();
    if (!OpenProcessToken(GetCurrentProcess(), 0x28, out token) ||  // adjust privileges | query
        !LookupPrivilegeValue(null, name, out p.Luid))
      throw new System.ComponentModel.Win32Exception();
    p.Count = 1;
    p.Attributes = 0;  // disabled
    // it succeeds without disabling a privilege that it can't find, and sets ERROR_NOT_ALL_ASSIGNED
    if (!AdjustTokenPrivileges(token, false, ref p, 16, IntPtr.Zero, IntPtr.Zero) ||
        Marshal.GetLastWin32Error() != 0)
      throw new System.ComponentModel.Win32Exception();
  }
}
'@
[NoPrivs]::Disable("SeBackupPrivilege")
[NoPrivs]::Disable("SeRestorePrivilege")
$rest = @($args | Select-Object -Skip 1)
if ($rest.Count) {
  $p = Start-Process -FilePath $args[0] -ArgumentList $rest -NoNewWindow -PassThru
} else {
  $p = Start-Process -FilePath $args[0] -NoNewWindow -PassThru
}
$null = $p.Handle  # keeps the process handle, so that ExitCode is set
$p.WaitForExit()
exit $p.ExitCode
