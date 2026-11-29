/*-*-mode:c++;indent-tabs-mode:nil;c-basic-offset:2;tab-width:8;coding:utf-8-*-│
│ vi: set et ft=cpp ts=2 sts=2 sw=2 fenc=utf-8                             :vi │
╚─────────────────────────────────────────────────────────────────────────────*/
#include <type_traits>

// _Float16 is the arithmetic type where the compiler has it, not ARM's
// __fp16 storage format, whose arithmetic is float's, as LLVM's libc math
// (which LLVM 23's APFloat uses) relies on.
#ifdef __FLT16_MANT_DIG__
static_assert(std::is_same<decltype(_Float16() + _Float16()), _Float16>::value);
static_assert(sizeof(_Float16) == 2);
typedef _Complex _Float16 cfloat16;
static_assert(sizeof(cfloat16) == 4);
#ifdef __aarch64__
static_assert(!std::is_same<_Float16, __fp16>::value);
#endif
#endif

int main(int argc, char *argv[]) {
#ifdef __FLT16_MANT_DIG__
  volatile _Float16 x = 3;
  if (x / 2 != (_Float16)1.5)
    return 1;
#endif
}
