#!/usr/bin/env bash
set -euo pipefail

layout=$1
bundle=$2
gcem="$RUNNER_TEMP/gcem"
archive="$RUNNER_TEMP/gcem.tar.gz"

mkdir -p "$gcem"
curl --fail --silent --show-error --location --retry 3 \
  https://codeload.github.com/kthohr/gcem/tar.gz/012ae73c6d0a2cb09ffe86475f5c6fba3926e200 \
  --output "$archive"
printf '%s  %s\n' 34ab0ee87a9eb26d3087fa9b49c2572ea8ee03db0c9705b83648301a3a3fc172 "$archive" | sha256sum -c -
tar --extract --gzip --file "$archive" --strip-components=1 --directory "$gcem"

base=docker://docker.io/library/ubuntu@sha256:b7521181b30c566b297c6b60a0a59124213353c05552c67c76285ffef2866486
clang_package=$(dpkg-query -W -f='${Version}' clang-18)
rootfs="$bundle/rootfs"

skopeo --override-os linux --override-arch amd64 copy --format oci "$base" "oci:$layout:benchmarks"
sudo umoci unpack --image "$layout:benchmarks" "$bundle"

sudo unshare --mount --propagation private bash -c '
  set -euo pipefail
  rootfs=$1
  clang_package=$2
  resolver="$rootfs/etc/resolv.conf"
  original="$rootfs/../resolv.conf.original"
  if [[ -L $resolver ]]; then
    mv "$resolver" "$original"
  fi
  touch "$resolver"
  mount --bind /etc/resolv.conf "$resolver"
  install -d "$rootfs/dev"
  mount --bind /dev "$rootfs/dev"
  export DEBIAN_FRONTEND=noninteractive
  chroot "$rootfs" apt-get update -qq
  chroot "$rootfs" apt-get install -y --no-install-recommends -o Dpkg::Use-Pty=0 \
    "clang-18=$clang_package" python3
  chroot "$rootfs" /usr/bin/clang++-18 --version
  printf "%s\n" "#include <array>" |
    chroot "$rootfs" /usr/bin/clang++-18 -std=c++20 -x c++ -fsyntax-only -
  umount "$resolver"
  if [[ -L $original ]]; then
    mv -T "$original" "$resolver"
  fi
' bash "$rootfs" "$clang_package"

source_dir="$rootfs/opt/ccmath"
sudo install -d -m 1777 "$rootfs/tmp"
sudo install -d "$source_dir/benchmarks/campaign" "$source_dir/benchmarks/src" "$source_dir/third-party/gcem"
sudo cp -R include "$source_dir/"
sudo cp -R benchmarks/src/standard "$source_dir/benchmarks/src/"
sudo cp benchmarks/campaign/{compile_bench.py,bencher_hardware.sh} "$source_dir/benchmarks/campaign/"
sudo cp -R "$gcem/include" "$gcem/LICENSE" "$gcem/NOTICE.txt" "$source_dir/third-party/gcem/"
sudo chroot "$rootfs" /usr/bin/python3 -B /opt/ccmath/benchmarks/campaign/compile_bench.py --list-functions
sudo umoci repack --image "$layout:benchmarks" "$bundle"
sudo chown -R "$(id -u):$(id -g)" "$layout"
