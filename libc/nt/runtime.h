#ifndef COSMOPOLITAN_LIBC_NT_RUNTIME_H_
#define COSMOPOLITAN_LIBC_NT_RUNTIME_H_
#include "libc/nt/struct/overlapped.h"
#include "libc/nt/thunk/msabi.h"
#include "libc/nt/typedef/handlerroutine.h"

/**
 * @fileoverview NT Obligatory Runtime Functions.
 *
 * These functions are placed in their own file because they're (a)
 * abstracted by the Cosmopolitan runtime; and (b) it helps GCC avoid
 * bloating binaries with debug information the user doesn't need.
 */

#define kNtCpUtf8          65001
#define kNtStdInputHandle  -10u
#define kNtStdOutputHandle -11u
#define kNtStdErrorHandle  -12u

#define GetCurrentProcess() -1

COSMOPOLITAN_C_START_

/**
 * Returns the Windows exit code for a process that exits with status
 * `rc` (if `sig` is 0) or that signal `sig` terminates.
 *
 * Windows has exit codes, not wait statuses. A native parent reads all
 * 32 bits; POSIX layers such as MSYS2 read the low byte only. So an
 * exit status is passed as it is. A signal becomes the NTSTATUS that
 * Windows itself reports for that event if it has one, and otherwise
 * 0x2B000080 | sig, whose low byte is the 128 + sig of shells. The low
 * byte of a signal's code is never zero, and none of these codes is
 * kNtStillActive or one of the 0x23xxxxxx codes with which execve()
 * hands a process handle to its parent.
 *
 * @see __proc_wstatus() which turns exit codes into wait statuses
 */
forceinline uint32_t __nt_exit_code(int rc, int sig) {
  switch (sig) {
    case 0:
      return rc & 255;
    case 2:
      return 0xC000013Au;  // SIGINT: kNtStatusControlCExit
    case 4:
      return 0xC000001Du;  // SIGILL: kNtStatusIllegalInstruction
    case 5:
      return 0x80000003u;  // SIGTRAP: kNtStatusBreakpoint
    case 7:
      return 0xC0000006u;  // SIGBUS: kNtStatusInPageError
    case 8:
      return 0xC0000094u;  // SIGFPE: kNtStatusIntegerDivideBYZero
    case 11:
      return 0xC0000005u;  // SIGSEGV: kNtStatusAccessViolation
    default:
      return 0x2B000080u | (sig & 127);
  }
}

char16_t *GetCommandLine(void) nosideeffect;
char16_t *GetEnvironmentStrings(void) __wur;
bool32 FreeEnvironmentStrings(char16_t *) paramsnonnull();
bool32 ReadFile(int64_t hFile, void *lpBuffer, uint32_t nNumberOfBytesToRead,
                uint32_t *lpNumberOfBytesRead,
                struct NtOverlapped *opt_lpOverlapped);
bool32 WriteFile(int64_t hFile, const void *lpBuffer,
                 uint32_t nNumberOfBytesToWrite,
                 uint32_t *lpNumberOfBytesWritten,
                 struct NtOverlapped *opt_lpOverlapped);
bool32 TerminateProcess(int64_t hProcess, uint32_t uExitCode);
void TerminateThisProcess(uint32_t dwWaitStatus) wontreturn;
void ExitProcess(uint32_t uExitCode) wontreturn;
uint32_t GetLastError(void) nosideeffect;
bool32 CloseHandle(int64_t hObject) dontthrow dontcallback;
intptr_t GetStdHandle(uint32_t nStdHandle) nosideeffect;
bool32 SetStdHandle(uint32_t nStdHandle, int64_t hHandle);
bool32 SetDefaultDllDirectories(unsigned dirflags);
bool32 ProcessPrng(void *RandomBuffer, uint32_t RandomBufferLength);
uint32_t GetModuleFileName(int64_t hModule, char16_t *lpFilename,
                           uint32_t nSize);
bool32 IsWow64Process2(intptr_t hProcess, uint16_t *out_pProcessMachine,
                       uint16_t *out_opt_pNativeMachine);

#if ShouldUseMsabiAttribute()
#include "libc/nt/thunk/runtime.inc"
#endif /* ShouldUseMsabiAttribute() */
COSMOPOLITAN_C_END_
#endif /* COSMOPOLITAN_LIBC_NT_RUNTIME_H_ */
