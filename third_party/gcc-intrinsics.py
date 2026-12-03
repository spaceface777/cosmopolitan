#!/usr/bin/env python3
# gcc-intrinsics.py <dir> <gcc include dir>: replaces the vendored GCC intrinsic headers in
# <dir> (third_party/aarch64 or third_party/intel, of a source tree or a toolchain's include/)
# with those of the GCC whose own headers are in <gcc include dir>
# (lib/gcc/<target>/<version>/include): <name>.h as <name>.internal.h, its includes of the other
# intrinsic headers as "third_party/<arch>/<name>.internal.h", the whole guarded by the
# architecture, and a system header, as GCC's own are: they aren't held to -Wall -Werror (the
# initializers of arm_neon.h's vectors miss braces). The builtins they call change between GCC
# versions, so they must be those of the GCC that compiles them. Headers that the new ones
# include but <dir> has none of (a later GCC's new ones) come along; a vendored header that the
# GCC no longer has stays, unused by the new ones. mm_malloc.h stays cosmo's own: GCC's declares
# posix_memalign() throw() in C++, unlike libc/mem/mem.h. (third_party/*/upgrade.sh run it.)
#
# As the earlier upgrade.sh did, the headers lose their comments and blank lines (through that
# GCC's own cpp, <root>/bin/<target>-cpp, or $CPP) and their includes of the C library's
# <std*.h>, which cosmo's headers declare already: so the next upgrade's diff shows only what
# GCC changed. The aarch64 "#pragma GCC aarch64" lines keep GCC's own header names.
import os
import re
import subprocess
import sys

dest, gcc = sys.argv[1], sys.argv[2]
cpp = os.environ.get("CPP") or os.path.normpath(os.path.join(  # gcc: <root>/lib/gcc/<target>/
    gcc, "../../../../../bin",                                 # <version>/include
    os.path.basename(os.path.dirname(os.path.dirname(os.path.normpath(gcc)))) + "-cpp"))
arch = os.path.basename(os.path.normpath(dest))  # aarch64 or intel
guard = {"aarch64": "__aarch64__", "intel": "__x86_64__"}[arch]


keep = {"mm_malloc"}  # cosmo's own versions, which the others still include
include = re.compile(r'^(\s*#\s*include\s*)[<"]([^>"]+)\.h[>"]', re.M)
stdinclude = re.compile(r'^#\s*include .std.*\n', re.M)


def strip(text):  # drops comments and blank lines, keeping the directives as they are
    for a, b in (("a", "aA"), ("__", "aB"), ("#", "aC")):  # so cpp only sees plain text
        text = text.replace(a, b)
    out = subprocess.run(  # through sh, which runs an APE where the kernel won't
        ["sh", "-c", 'exec "$0" -P -E -', cpp], input=text, capture_output=True, text=True)
    if out.returncode:
        sys.exit("gcc-intrinsics: %s failed: %s" % (cpp, out.stderr))
    text = out.stdout
    for a, b in (("aC", "#"), ("aB", "__"), ("aA", "a")):
        text = text.replace(a, b)
    return text


have = {f[: -len(".h")] for f in os.listdir(gcc) if f.endswith(".h")}
todo = [f[: -len(".internal.h")] for f in os.listdir(dest) if f.endswith(".internal.h")]
todo = [n for n in todo if n in have]
done = set()
while todo:
    name = todo.pop()
    if name in done:
        continue
    done.add(name)
    if name in keep:
        continue
    with open(os.path.join(gcc, name + ".h"), encoding="utf-8") as f:
        text = f.read()

    def rewrite(m):  # all includes left are of other intrinsic headers
        n = m.group(2)
        if n in have:
            todo.append(n)
        return '%s"third_party/%s/%s.internal.h"' % (m.group(1), arch, n)

    text = re.sub(r'^#\s+include', '#include', text, flags=re.M)
    text = strip(include.sub(rewrite, stdinclude.sub("", text)))
    with open(os.path.join(dest, name + ".internal.h"), "w", encoding="utf-8") as f:
        f.write("#if defined(%s) && !(__ASSEMBLER__ + __LINKER__ + 0)\n" % guard)
        f.write("#pragma GCC system_header\n")
        f.write(text)
        f.write("#endif\n")
print("gcc-intrinsics: %d headers in %s from %s" % (len(done - keep), dest, gcc))
