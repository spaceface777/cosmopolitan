# Makes the old base's cosmocc.sh use release 2026.12.22-98, which was built from that base;
# the one it names is older than its own ABI check. Only for comparing two builds.
import re
p = '.github/scripts/cosmocc.sh'
s = open(p).read()
new = {
    'cosmocc-gcc-amd64.tar.xz': 'a4b9d29ed0f62b5301e9d92e91572f0c0d4a61c6a7c23d7061fbe12c21834a8a',
    'cosmocc-gcc-arm64.tar.xz': '4e072c7d6cb0a1b56e2d5edbde45b929af180b8ccaadff9244ae4737142f8abe',
    'bsdtar': 'c90e4da237f3a0a75d88bd96e02d5e6be98bef98ec9aa5d6421eb9bebd370d0f',
}
s, n = re.subn(r'^COSMOCC_RELEASE=.*$', 'COSMOCC_RELEASE=2026.12.22-98', s, flags=re.M)
assert n == 1
for f, h in new.items():
    s, n = re.subn(r'^[0-9a-f]{64}  ' + re.escape(f) + '$', h + '  ' + f, s, flags=re.M)
    assert n == 1, f
open(p, 'w').write(s)
