#!/usr/bin/env bash
set -euo pipefail

family=$1
version=$2
profile=$3
root=$PWD
stage="$RUNNER_TEMP/ccmath-toolchain"
cache="$RUNNER_TEMP/compiler-cache"
mkdir -p "$stage" "$cache"

download() {
    local url=$1 digest=$2 destination=$3
    if [[ ! -f "$destination" ]]; then
        curl --fail --location --silent --show-error --retry 3 --retry-all-errors --output "$destination" "$url"
    fi
    echo "$digest  $destination" | sha256sum --check
}

ce_archive() {
    local package=$1 digest=$2
    download "https://compiler-explorer.s3.amazonaws.com/opt/$package.tar.xz" "$digest" "$cache/$package.tar.xz"
    tar -xJf "$cache/$package.tar.xz" -C "$stage"
}

case "$family:$version" in
    gcc:11.1.0|gcc:16.2.0)
        if [[ $version == 11.1.0 ]]; then
            digest=363f0f66ed9c86cf14958d65ada16a4e33a49f15e2f0e432592e515a56971fb6
        else
            digest=7bffbfc6b2eb997a7a6e3cbd013372b41de5746850ded8b6453f9820e5678828
        fi
        ce_archive "gcc-$version" "$digest"
        cxx="$stage/gcc-$version/bin/g++"
        export LD_LIBRARY_PATH="$stage/gcc-$version/lib64${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
        ;;
    clang:9.0.0)
        ce_archive gcc-9.3.0 c4a3163eac0a508f9c67291b0d697e07acf994b5a213066ec690308c8ae4b2d3
        ce_archive clang-9.0.0 99238ece5d71486463e3185585279e831d50985bf81b11b5104fef36b2a2fa23
        cxx="$stage/clang-9.0.0/bin/clang++"
        export COMPILER_FLAGS="--gcc-toolchain=$stage/gcc-9.3.0"
        ;;
    clang:23.1.7)
        package="LLVM-$version-Linux-X64"
        if [[ ! -x "$cache/$package/bin/clang++" ]]; then
            download "https://github.com/llvm/llvm-project/releases/download/llvmorg-$version/$package.tar.zst" \
                bfee2ae6c504a25959214f4af7bfaa7e29b4aaef54f98f59daa3385449c5baf0 "$stage/llvm.tar.zst"
            zstd --long=30 -dc "$stage/llvm.tar.zst" | python3 "$root/.github/ci/compiler-extract-llvm.py" "$cache" "$package"
        fi
        cxx="$cache/$package/bin/clang++"
        ;;
    aocc:3.2.0|aocc:6.0.0)
        if [[ $version == 3.2.0 ]]; then
            path=aocc-compiler
            digest=98ef7f3007fa40105f2a7fdb94e7f5869495c353f3ec558c32442d9b83f75201
        else
            path=aocc/aocc-6-0
            digest=917c0228eb662ccd6ddb023e4b59a70578769804c853d9bb24e20aefed503e5e
        fi
        download "https://download.amd.com/developer/eula/$path/aocc-compiler-${version}_1_amd64.deb" "$digest" "$stage/aocc.deb"
        sudo apt-get update -qq
        sudo apt-get install -y --no-install-recommends "$stage/aocc.deb"
        cxx="/opt/AMD/aocc-compiler-$version/bin/clang++"
        ;;
    icx:2021.1.2|icx:2026.2.1)
        download https://apt.repos.intel.com/intel-gpg-keys/GPG-PUB-KEY-INTEL-SW-PRODUCTS.PUB \
            db932ba032a71f732dc415eef5f4f185fc7ae768487d7a357bc2772746b6c48c "$stage/intel.asc"
        sudo gpg --batch --dearmor --output /usr/share/keyrings/ccmath-intel.gpg "$stage/intel.asc"
        echo 'deb [signed-by=/usr/share/keyrings/ccmath-intel.gpg] https://apt.repos.intel.com/oneapi all main' | sudo tee /etc/apt/sources.list.d/ccmath-intel.list
        sudo apt-get update -qq
        if [[ $version == 2021.1.2 ]]; then
            package=intel-oneapi-compiler-dpcpp-cpp-2021.1.2=2021.1.2-266
            cxx="/opt/intel/oneapi/compiler/$version/linux/bin/icpx"
            export LD_LIBRARY_PATH="/opt/intel/oneapi/compiler/$version/linux/compiler/lib/intel64_lin${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
        else
            package=intel-oneapi-compiler-dpcpp-cpp-2026.2=2026.2.1-990
            cxx="/opt/intel/oneapi/compiler/2026.2/bin/icpx"
        fi
        sudo apt-get install -y --no-install-recommends "$package"
        ;;
    nvhpc:22.7|nvhpc:26.11)
        if [[ $version == 22.7 ]]; then
            package=nvhpc-22-7_22.7_amd64.deb
            digest=3a364ddf553ac328249eb85278cbe642b805bf3cef56d276e73ac27e1eca6420
        else
            package=nvhpc-26-11_26.11-0_amd64.deb
            digest=3fdcae555ce694bab20f6eb16a540fc84ecf8b927b3558d5b439f64976bef712
        fi
        nvroot="opt/nvidia/hpc_sdk/Linux_x86_64/$version/compilers"
        nvfiles=("./$nvroot")
        if [[ $version == 26.11 ]]; then
            nvfiles+=("./${nvroot%/*}/cuda/13.4/version.json")
        fi
        if [[ ! -f "$cache/nvhpc-compilers.tar.zst" ]]; then
            mkfifo "$stage/nvhpc.hash-input"
            sha256sum < "$stage/nvhpc.hash-input" > "$stage/nvhpc.sha256" &
            hash_pid=$!
            curl --fail --location --silent --show-error "https://developer.download.nvidia.com/hpc-sdk/ubuntu/amd64/$package" |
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

args=()
if [[ $profile == current ]]; then
    args+=(--run-consumer)
fi

python3 "$root/.github/ci/compiler-check.py" "$family" "$version" "$cxx" "${args[@]}"
