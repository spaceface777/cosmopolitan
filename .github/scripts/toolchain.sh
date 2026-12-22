#!/bin/bash
# toolchain.sh DIR: puts the compilers of cosmocc-build's branch rebase-5.1 (run 51097750460),
# which no release has, into DIR as cosmocc.sh wants them. Joins the package parts in that
# project's public build cache, each pinned by its digest. Only for testing that branch.
set -euo pipefail
COMMIT=dffdffaeebbdffdbeacd7de971c09b246deab034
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
early-deps-amd64 0ec6318571cc20c335486e66869b8638960afb8544fc345a4e22efa2cfd7b1ae
early-deps-arm64 c9835915caaf1413b57764c859ccb8c92eadaa1073c4cfa290f5fbaef99501cf
early-gcc-amd64 a18270183100de4a65b35342886ccc9d6e9d74830020cc1cf35b8518500e416b
early-gcc-arm64 2017c4811c003d703d1ad1cb4a589d070636064ad3f0bf88cf522572e227c9c8
early-libc-amd64 1691b11bebbfd3158cf88585fde1a4059ee4975f65be779602333bc738dd2db3
early-libc-arm64 bc8c9ca4126ae74052ef0bd7bff9b1949d8036f8885a8f97b1178c5ef0ea3fb5
early-llvm-amd64 f46e62335cf0fa68a7627a0b2c12536c01458833c474a4607ef7d19b13b93b46
early-llvm-arm64 e70cea43510b23babab978f5f666900ece212bed4f58473e110582e74e81e03c
early-userspace-amd64 481c9c766254c05b2485bed385ed60f4071a1ece7ac9407d8f35b20f59f5e6a6
early-userspace-arm64 7c6f803c51928758cb29661b9f819701e8227814857d4a2df8bc69a403359842
part-base d6ca4bfd30f69b8c54730c5a1b80e1ce27e49c6b0bd30d32cc1edb35d0e2cf53
part-gcc-amd64 e71c640691fe8664640f424b5beea90ace4d73e15f8a9eaaab0b0f3916cf560f
part-gcc-arm64 deb98d1f2101edfe0fafd1458f9dd3c7126d27cf5457d07597c8691af7e935ee
part-llvm-amd64 23ce9b723f0cb4664601a000e0900ac94b51739ef07b61afb63674997295f5f0
part-llvm-arm64 90b331d935db46c8b89b382af7f597712d89511da4534e10ad80f7d03baefcdb
part-metadata-amd64 79f9839a0a59d764bb7a2ecc217fc0a44c1a3c864e4ab571c1b9a9311a5e9b1c
part-metadata-arm64 998bccddd2cf5c037c4dcf1f0b12f701c1b0c95f15f2571797975adacb6959bd
part-userspace-amd64 88c8265c3579a39d585701b6bbeca1982a178966364f05abcf85eb1d02db905a
part-userspace-arm64 bc02672a474191a0edadc8e21c7119b1a28cd8486e05a69e171e78af83d5ced3
pkg/full-fat a8b1976ab48dc57bae7873edb09aede4e1e88abff2d24be523b35966f94370c3
pkg/gcc-amd64 3d232a1ada36eaae63af16692ddc72f3ebe3c98b9128b0bdd831a6c70da58b44
pkg/gcc-arm64 72b49d4adfefa840d8a8d96b15edc06abd86bae131f74fc7804941702d08c80a
PARTS
for a in amd64 arm64; do
  python3 -I package-parts.py assemble root gcc-$a "$OUT/cosmocc-gcc-$a.tar.xz"
done
cp root/pkg/full-fat/bsdtar install.sh install.ps1 "$OUT/"
(cd "$OUT" && sha256sum -- cosmocc-gcc-*.tar.xz bsdtar install.sh install.ps1 >SHA256SUMS)
