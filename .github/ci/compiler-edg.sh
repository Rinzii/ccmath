#!/usr/bin/env bash

gcc_version=13
if [[ $version == 6.3 ]]; then
    gcc_version=11
fi
host_cc="/usr/bin/gcc-$gcc_version"
host_cxx="/usr/bin/g++-$gcc_version"
if [[ ! -x "$host_cxx" ]]; then
    sudo apt-get update -qq
    sudo apt-get install -y --no-install-recommends "g++-$gcc_version"
fi
ce_archive edg-7.0 c215d0405e1e867079256525defc88dec494a79e2ec38db3824c7ab6eab5a8a5

edg_tools="$stage/edg-7.0/tools"
if [[ $family == edg-gnu ]]; then
    mode=gcc
else
    mode=default
fi

edg_install="$stage/edg-7.0/$mode"
export EDG_BASE="$edg_install/base"
export CPFE="$edg_install/bin/cpfe"
if [[ $version != 7.0 ]]; then
    case "$version" in
        6.5)
            revision=3ec2bc568142a0c5eb2119b8cef62cc7544db575
            digest=4a98144813f6b61d9f4dcab2ef5e9cb7ca91c33ba789a1e87f53cb7eb15b52a1
            ;;
        6.3)
            revision=4f7340bfb4d6d8a13a5ed4c9f881ea735ba98192
            digest=d85c110b3373b45267352c96b2a65ef55b3aa174ff5387f179925ac9c6fd8e57
            ;;
        *) exit 1 ;;
    esac
    if [[ ! -x "$cache/cpfe" ]]; then
        download "https://codeload.github.com/edgcpp/compiler/tar.gz/$revision" "$digest" "$stage/edg.tar.gz"
        mkdir "$stage/edg-src"
        tar -xzf "$stage/edg.tar.gz" --strip-components=1 -C "$stage/edg-src"
        (
            cd "$stage/edg-src/src" || exit 1
            "$host_cxx" -std=c++14 -w -I. -x c++ ../util/mk_errinfo.c -o ../mk_errinfo
            ../mk_errinfo error_msg.txt error_tag.txt err_codes.h err_data.h
            printf '%s\0' ./*.c | xargs -0 -P "$(nproc)" -n1 "$host_cxx" -std=c++14 -DCONFIG_FOR_GPP_HEADER_COMPATIBILITY=1 -w -x c++ -c
            "$host_cxx" -s ./*.o -o "$cache/cpfe"
        )
    fi
    export CPFE="$cache/cpfe"
fi

export ECCP_LIBDIR="$edg_install/lib"
export EDG_C_TO_OBJ_COMPILER="$host_cc"
export EDG_MUNCH_PATH="$edg_install/bin/edg_munch"
export EDG_DECODE_PATH="$edg_install/bin/edg_decode"
export EDG_PRELINK_PATH="$edg_install/bin/edg_prelink"
export ECCP="$edg_install/bin/eccp"
export EDG_RUNTIME_LIB=edgrt
export EDG_C_TO_OBJ_DEFAULT_OPTIONS=-w
if [[ $mode == gcc ]]; then
    mkdir -p "$EDG_BASE/lib"
    (cd "$EDG_BASE/lib" && bash "$edg_tools/make_predef_macro_table" --g++ "$host_cxx" --gcc "$host_cc")
    EDG_GCC_INCL_SCRAPE=$("$edg_tools/edg-scrape-compiler" --compiler-path="$host_cxx" --lang=c++ gcc includes)
    EDG_GCC_CINCL_SCRAPE=$("$edg_tools/edg-scrape-compiler" --compiler-path="$host_cc" --lang=c gcc includes)
    gnu_version=$("$edg_tools/edg-scrape-compiler" --compiler-path="$host_cc" --lang=c gcc version)
    export EDG_GCC_INCL_SCRAPE EDG_GCC_CINCL_SCRAPE
    export EDG_CPFE_DEFAULT_OPTIONS="--gnu $gnu_version"
fi

cxx="$ECCP"
