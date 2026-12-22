#!/bin/bash
# toolchain.sh DIR: puts the compilers of cosmocc-build's branch rebase-5.1 (run 51147279034),
# which no release has, into DIR as cosmocc.sh wants them. Joins the package parts in that
# project's public build cache, each pinned by its digest. Only for testing that branch.
set -euo pipefail
COMMIT=fbbbaffcbacbececccdfd98e60972c66567cf722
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
early-deps-amd64 8de1dea5ba7928bb867110b1ecd5e0c7f7786d11bbc8cb1e4c083c005af700a8
early-deps-arm64 7ff2a9d25ed8fb27a2af5615bd250f2d0141820c9e5e15c82446261c34518df3
early-gcc-amd64 b328e09827f2bb4dedb447641ba258b84e798c717066e467053e7b6b1bca7149
early-gcc-arm64 34fef0e04f8fdddbefd512bd0648ac32bd0bb040b0f67a08290389d5169a81eb
early-libc-amd64 84e16110387a4fe15e0c2cda3583970e86a4c2fabe4b4bc6513a14f1e88914df
early-libc-arm64 78a26ea792f2467bd740bd145dba0534f5f516e085f3756390291c492fb0dcbe
early-llvm-amd64 cbe5306cd388069fa9fa79761da94982eaf8ddd0a19d46810e76fcd219dfbc8c
early-llvm-arm64 15e2a26141e6fed2ea0a4c179dd6f7940554f267fbf304ab68cde0506444632f
early-userspace-amd64 e2299d32b88f81a29f4b5d32bde370fbb61b8edd54aa4976e9bd25fa4e179d67
early-userspace-arm64 04f9be413f3d1bb099640d40c1dcaa418d951a04301f665532e1962264053335
part-base 7a5109188f6bc3c282d1ffe94be85c38b6952bc82985328305badaa5c4eda8e7
part-gcc-amd64 61da21b7c5ef9db7c0b7f9cd368bab1dc37c0f4645d91f3fae4042f4395101ab
part-gcc-arm64 db05dec53c2cbc5c4162512d02c99cc9b289ec6429a9cda4c7f965fbc98824d0
part-llvm-amd64 bf786c2fd661c6f762364a929e224dfc3d80fc8354b76a29630329cf9c82337e
part-llvm-arm64 1a478667941a499a1af9b8eb6b5256470a41f8f7aedf61f337b60645a6533b9c
part-metadata-amd64 b850200e56c03dccadf2191c3989ad60e1c6556099f95666f44562e5d3769f0b
part-metadata-arm64 2a8ecb5365613ae98f16884a8e7453559e4977294015fbe5c4560060ad747c1f
part-userspace-amd64 2a8a8c9dec322df40873ef04fdc60e7b2c23d86c854b2ebb410b0751b0771acb
part-userspace-arm64 15d9b788c9a11592b86c85e0e0d29239718b37a8320c634db3523b58876970e8
pkg/full-fat 5bd571e12e1648e1289b429b4bec6c4c49c9e7e8342a16a3910661acb019ddab
pkg/gcc-amd64 f76570fd83d12897776462d9f3df6bf412696f177445b3657af68932844f6074
pkg/gcc-arm64 c3db282fc0a57a4145b43032e5f2cd9c7972c0d0c54ffec9b1dd5eb2119f55e5
PARTS
for a in amd64 arm64; do
  python3 -I package-parts.py assemble root gcc-$a "$OUT/cosmocc-gcc-$a.tar.xz"
done
cp root/pkg/full-fat/bsdtar install.sh install.ps1 "$OUT/"
(cd "$OUT" && sha256sum -- cosmocc-gcc-*.tar.xz bsdtar install.sh install.ps1 >SHA256SUMS)
