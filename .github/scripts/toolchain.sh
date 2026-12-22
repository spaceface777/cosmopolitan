#!/bin/bash
# toolchain.sh DIR: puts the compilers of cosmocc-build's branch rebase-5.1 (run 51071565533),
# which no release has, into DIR as cosmocc.sh wants them. Joins the package parts in that
# project's public build cache, each pinned by its digest. Only for testing that branch.
set -euo pipefail
COMMIT=cbcdfbefedbdedcbfecab089185cf2aba344fb35
PARTS_PY=76428bdff558e02797573fbd1b243dc7330f4fc7899c076bc3d6f9535c7615f7
IMG=spaceface777/cosmocc-build-cache
OUT=$(mkdir -p "$1" && cd "$1" && pwd)
T=$(mktemp -d)
cd "$T"
raw=https://raw.githubusercontent.com/spaceface777/cosmocc-build/$COMMIT/dist
curl -fsSL --retry 5 --retry-all-errors --remote-name-all \
  $raw/package-parts.py $raw/install.sh $raw/install.ps1
echo "$PARTS_PY  package-parts.py" | sha256sum -c -
token=$(curl -fsS --retry 5 "https://ghcr.io/token?service=ghcr.io&scope=repository:$IMG:pull" | jq -r .token)
while read -r dir digest; do
  curl -fsSL --retry 5 --retry-all-errors -H "Authorization: Bearer $token" -o blob \
    "https://ghcr.io/v2/$IMG/blobs/sha256:$digest"
  echo "$digest  blob" | sha256sum -c --quiet -
  mkdir -p "root/$dir"
  tar -C "root/$dir" -xf blob
done <<'PARTS'
early-deps-amd64 d2b268d64f2c116e393e1ac640fb14c1fc7cbe12071c4faa427a62c8d5d8d092
early-deps-arm64 a07f9103a4b6dfde4e754caf5d7a4891079ef0ae020d6f8cd80c689fac798d24
early-gcc-amd64 919a67d97d9fe2fc3c5533b0a2a6fdcf32dbe3e4288f6056219fb01225f5c490
early-gcc-arm64 ec99c82ead8e5dbba9993b1cadcb6325905e207eff787d741f701430042ad29c
early-libc-amd64 b8fdb5beec1f9364124da52660707a6f7ba8dfca3514f1638810cfffe1866b64
early-libc-arm64 31e6aa31a5ef767e7b7e2d608c752f44a3fefa1cd5cab5f1c9368cb2099d9e0b
early-llvm-amd64 25c80f29f500cb1113390d76e8a4ed5a181f26f8bc2499a11dc16255872e9929
early-llvm-arm64 b7c916192caff2e3b2b321bebee420911e0fcabf88b9ca9795e3aefe2f69fb48
early-userspace-amd64 b408a64be39a1729d5ea450b8f1b97226032dab9bf8c28e7803579aecac54acb
early-userspace-arm64 c1608491e9a0880178eb3946e9cdd91c3e3dc05e151bc96d84420178e50af8f3
part-base b1da0b489cda4c75e97be2ec4be8cd4982965533dd9b2dd922165de1c64ae7e3
part-gcc-amd64 2c2b6788fa793c346109ce4813c752537fec8998022ba1b09985b227a1ac23d7
part-gcc-arm64 7e92fd83d2247d5f0c0a60f13dab897b4d0059aa60cd068994c83fd55994e0e6
part-llvm-amd64 d82c054245fc405a0562add27387398a1a1cf2b22f1fcb78d0bc6c85de9aed87
part-llvm-arm64 3f20d9815cdc40fabec18f1639526756cac415d3d2a1c9ddd7d465502d2620a9
part-metadata-amd64 445d62176448d7af68c91c73ddce93ba23507df1794c29215605ccc62a5aa457
part-metadata-arm64 2ce063ab011fd4311c4ad21491692a9242070d5c37896b4992180219e0f5eafa
part-userspace-amd64 ae7b24db8dc910aa4b296e7a90a4160dec9bbf53ea277f2d3f89ad6761366387
part-userspace-arm64 687053066377ab289dee1cef9411921e4d466f1663978ea1a69dca32a126f8b3
pkg/full-fat 0cd93a89b602e2d012ab84dd4f90f8a448df1e66c6b4f8de37ef49b60a6616dd
pkg/gcc-amd64 bf89b4b130c5ddfd9b8cd189cafa056faccf54b813e8a1e721a21b8d19cb763b
pkg/gcc-arm64 ab008b0d2b7b1e48fb92935348596c1fe74a10210b8622c1dc88b8628a64b88f
PARTS
for a in amd64 arm64; do
  python3 -I package-parts.py assemble root gcc-$a "$OUT/cosmocc-gcc-$a.tar.xz"
done
cp root/pkg/full-fat/bsdtar install.sh install.ps1 "$OUT/"
(cd "$OUT" && sha256sum -- cosmocc-gcc-*.tar.xz bsdtar install.sh install.ps1 >SHA256SUMS)
