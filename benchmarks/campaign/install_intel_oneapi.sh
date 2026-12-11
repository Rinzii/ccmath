#!/usr/bin/env bash
set -euo pipefail

mode=${1:?Select libm or icpx.}
case "$mode" in
  libm|icpx) ;;
  *) printf 'Unknown Intel oneAPI mode: %s\n' "$mode" >&2; exit 1 ;;
esac

release=2026.2
version=2026.2.1-990
compiler_root="/opt/intel/oneapi/compiler/$release"
compiler_package="intel-oneapi-dpcpp-cpp-$release"
docs="$compiler_root/share/doc/compiler"
redist="$docs/credist.txt"
keyring=/usr/share/keyrings/ccmath-intel-oneapi.gpg
curl --fail --silent --show-error --location --retry 3 \
  https://apt.repos.intel.com/intel-gpg-keys/GPG-PUB-KEY-INTEL-SW-PRODUCTS.PUB |
  gpg --dearmor | sudo tee "$keyring" > /dev/null
printf 'deb [arch=amd64 signed-by=%s] https://apt.repos.intel.com/oneapi all main\n' "$keyring" |
  sudo tee /etc/apt/sources.list.d/ccmath-intel-oneapi.list > /dev/null
sudo apt-get update -qq

packages=("intel-oneapi-compiler-shared-runtime-$release=$version" "intel-oneapi-compiler-dpcpp-cpp-common-$release=$version")
if [[ $mode == icpx ]]; then
  packages+=("$compiler_package=$version")
fi

sudo apt-get install -y --no-install-recommends "${packages[@]}"
if [[ $mode == libm ]]; then
  staging=$(mktemp -d "$RUNNER_TEMP/intel-oneapi-redistributables.XXXXXX")
  (
    cd "$staging"
    apt-get download "$compiler_package=$version"
    dpkg-deb --fsys-tarfile ./*.deb | tar -xOf - "./${redist#/}" > credist.txt
  )
  redist="$staging/credist.txt"
else
  "$compiler_root/bin/icpx" --version
  printf 'ONEAPI_CXX=%s/bin/icpx\n' "$compiler_root" >> "$GITHUB_ENV"
fi

test -s "$compiler_root/lib/libimf.so"
test -s "$compiler_root/lib/libintlc.so.5"
test -s "$redist"
test -s "$docs/licensing/c/LICENSE"
test -s "$docs/licensing/c/third-party-programs.txt"
{
  printf 'ONEAPI_LIBDIR=%s/lib\n' "$compiler_root"
  printf 'ONEAPI_REDIST=%s\n' "$redist"
  printf 'ONEAPI_LICENSE=%s/licensing/c/LICENSE\n' "$docs"
  printf 'ONEAPI_NOTICES=%s/licensing/c/third-party-programs.txt\n' "$docs"
} >> "$GITHUB_ENV"
