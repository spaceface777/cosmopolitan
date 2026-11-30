/*-*-mode:c++;indent-tabs-mode:nil;c-basic-offset:2;tab-width:8;coding:utf-8-*-│
│ vi: set et ft=cpp ts=2 sts=2 sw=2 fenc=utf-8                             :vi │
╚─────────────────────────────────────────────────────────────────────────────*/
#include <cerrno>
#include <system_error>

// Built as C++17 (BUILD.mk), as LLVM is: comparing an error_code with an
// errc must pick the standard error_condition overloads, and match by
// errno, whatever errc's values are on cosmo.
static_assert(__cplusplus < 202002L);

int main() {
  std::error_code noent(ENOENT, std::system_category());
  if (noent != std::errc::no_such_file_or_directory)
    return 1;
  if (!(noent == std::errc::no_such_file_or_directory))
    return 2;
  if (noent == std::errc::permission_denied)
    return 3;
  if (std::errc::no_such_file_or_directory != noent)
    return 4;
  std::error_code made = std::make_error_code(std::errc::file_exists);
  if (made != std::errc::file_exists || made.value() != EEXIST)
    return 5;
  std::error_code explicit_ec(std::errc::invalid_argument);
  if (explicit_ec.value() != EINVAL || explicit_ec != std::errc::invalid_argument)
    return 6;
  return 0;
}
