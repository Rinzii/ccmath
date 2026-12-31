#!/usr/bin/env bash
set -euo pipefail

family=$1
version=$2
root=$PWD
stage="$RUNNER_TEMP/ccmath-toolchain"
cache="$RUNNER_TEMP/compiler-cache"
mkdir -p "$stage" "$cache"

download() {
    bash "$root/.github/ci/download.sh" "$@"
}

ce_archive() {
    local package="$1-$2"
    download "$1" "$cache/$package.tar.xz" "$2"
    tar -xJf "$cache/$package.tar.xz" -C "$stage"
}

case "$family:$version" in
    gcc:11.1.0|gcc:16.2.0)
        ce_archive gcc "$version"
        cxx="$stage/gcc-$version/bin/g++"
        export LD_LIBRARY_PATH="$stage/gcc-$version/lib64${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
        ;;
    clang:9.0.0)
        ce_archive gcc 9.3.0
        ce_archive clang "$version"
        cxx="$stage/clang-9.0.0/bin/clang++"
        export COMPILER_FLAGS="--gcc-toolchain=$stage/gcc-9.3.0"
        ;;
    clang:23.1.8)
        package="LLVM-$version-Linux-X64"
        if [[ ! -x "$cache/$package/bin/clang++" ]]; then
            download llvm "$stage/llvm.tar.zst" "$version"
            zstd --long=30 -dc "$stage/llvm.tar.zst" | python3 "$root/.github/ci/compiler-extract-llvm.py" "$cache" "$package"
        fi
        cxx="$cache/$package/bin/clang++"
        ;;
    aocc:3.2.0|aocc:6.0.0)
        download aocc "$stage/aocc.deb" "$version"
        bash "$root/.github/ci/install-apt.sh" "$stage/aocc.deb"
        cxx="/opt/AMD/aocc-compiler-$version/bin/clang++"
        ;;
    icx:2021.1.2|icx:2026.3.1)
        download intel-key "$stage/intel.asc"
        sudo gpg --batch --dearmor --output /usr/share/keyrings/ccmath-intel.gpg "$stage/intel.asc"
        echo 'deb [signed-by=/usr/share/keyrings/ccmath-intel.gpg] https://apt.repos.intel.com/oneapi all main' | sudo tee /etc/apt/sources.list.d/ccmath-intel.list

        if [[ $version == 2021.1.2 ]]; then
            series=$version
            revision=266
            cxx="/opt/intel/oneapi/compiler/$version/linux/bin/icpx"
            export LD_LIBRARY_PATH="/opt/intel/oneapi/compiler/$version/linux/compiler/lib/intel64_lin${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
        else
            series=${version%.*}
            revision=677
            cxx="/opt/intel/oneapi/compiler/$series/bin/icpx"
        fi

        pin="$series=$version-$revision"
        bash "$root/.github/ci/install-apt.sh" "intel-oneapi-compiler-dpcpp-cpp-$pin" "intel-oneapi-dpcpp-cpp-$pin"
        ;;
    nvhpc:22.7|nvhpc:26.11)
        nvroot="opt/nvidia/hpc_sdk/Linux_x86_64/$version/compilers"
        nvfiles=("./$nvroot")
        if [[ $version == 26.11 ]]; then
            nvfiles+=("./${nvroot%/*}/cuda/13.4/version.json")
        fi
        if [[ ! -f "$cache/nvhpc-compilers.tar.zst" ]]; then
            url=$(download nvhpc --url "$version")
            digest=$(download nvhpc --sha256 "$version")
            mkfifo "$stage/nvhpc.hash-input"
            sha256sum < "$stage/nvhpc.hash-input" > "$stage/nvhpc.sha256" &
            hash_pid=$!
            curl --proto '=https' --proto-redir '=https' --fail --location --silent --show-error \
                --connect-timeout 10 --speed-limit 1024 --speed-time 30 --max-time 1200 "$url" |
                tee "$stage/nvhpc.hash-input" |
                { dpkg-deb --fsys-tarfile - && cat >/dev/null; } |
                tar --ignore-zeros -xf - -C "$stage" "${nvfiles[@]}"
            wait "$hash_pid"
            read -r actual _ < "$stage/nvhpc.sha256"
            [[ "$actual" == "$digest" ]]
            tar -C "$stage" -cf - "${nvfiles[@]}" | zstd -T2 -3 -o "$cache/nvhpc-compilers.tar.zst"
        else
            tar --zstd -xf "$cache/nvhpc-compilers.tar.zst" -C "$stage"
        fi
        cxx="$stage/$nvroot/bin/nvc++"
        "$stage/$nvroot/bin/makelocalrc" -x "$stage/$nvroot/bin" -gcc /usr/bin/gcc -gpp /usr/bin/g++ -g77 /usr/bin/gfortran
        ;;
    edg-default:*|edg-gnu:*)
        source .github/ci/compiler-edg.sh
        ;;
    *)
        echo "Unknown compiler release $family $version" >&2
        exit 1
        ;;
esac

python3 "$root/.github/ci/compiler-check.py" "$family" "$version" "$cxx" --run-consumer
