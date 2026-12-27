#!/usr/bin/env bash
set -euo pipefail

release=2026.2
version=2026.2.1-990
compiler_root="/opt/intel/oneapi/compiler/$release"
compiler_package="intel-oneapi-dpcpp-cpp-$release"
docs="$compiler_root/share/doc/compiler"
redist="$docs/credist.txt"
keyring=/usr/share/keyrings/ccmath-intel-oneapi.gpg
key=$(mktemp "$RUNNER_TEMP/intel-oneapi-key.XXXXXX")
curl --fail --silent --show-error --location --retry 3 --output "$key" \
  https://apt.repos.intel.com/intel-gpg-keys/GPG-PUB-KEY-INTEL-SW-PRODUCTS.PUB
echo "db932ba032a71f732dc415eef5f4f185fc7ae768487d7a357bc2772746b6c48c  $key" | sha256sum --check
gpg --dearmor < "$key" | sudo tee "$keyring" > /dev/null
printf 'deb [arch=amd64 signed-by=%s] https://apt.repos.intel.com/oneapi all main\n' "$keyring" |
  sudo tee /etc/apt/sources.list.d/ccmath-intel-oneapi.list > /dev/null
sudo apt-get update -qq

packages=("intel-oneapi-compiler-shared-runtime-$release=$version")
if [[ ${1:-} != --runtime-only ]]; then
  packages+=("intel-oneapi-compiler-dpcpp-cpp-common-$release=$version")
fi
sudo apt-get install -y --no-install-recommends "${packages[@]}"

test -s "$compiler_root/lib/libimf.so"
test -s "$compiler_root/lib/libintlc.so.5"
printf 'ONEAPI_LIBDIR=%s/lib\n' "$compiler_root" >> "$GITHUB_ENV"
if [[ ${1:-} == --runtime-only ]]; then
  exit 0
fi

staging=$(mktemp -d "$RUNNER_TEMP/intel-oneapi-redistributables.XXXXXX")
(
  cd "$staging"
  apt-get download "$compiler_package=$version"
  dpkg-deb --fsys-tarfile ./*.deb | tar -xOf - "./${redist#/}" > credist.txt
)
redist="$staging/credist.txt"

test -s "$redist"
test -s "$docs/licensing/c/LICENSE"
test -s "$docs/licensing/c/third-party-programs.txt"
{
  printf 'ONEAPI_REDIST=%s\n' "$redist"
  printf 'ONEAPI_LICENSE=%s/licensing/c/LICENSE\n' "$docs"
  printf 'ONEAPI_NOTICES=%s/licensing/c/third-party-programs.txt\n' "$docs"
} >> "$GITHUB_ENV"
