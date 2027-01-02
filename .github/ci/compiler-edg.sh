#!/usr/bin/env bash

gcc_version=13
host_cc="/usr/bin/gcc-$gcc_version"
host_cxx="/usr/bin/g++-$gcc_version"
if [[ ! -x "$host_cxx" ]]; then
    bash .github/ci/install-apt.sh "g++-$gcc_version"
fi
ce_archive edg 7.0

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
    [[ $version == 6.5 ]] || exit 1

    if [[ ! -x "$cache/cpfe" ]]; then
        download edg "$stage/edg.tar.gz" "$version"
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
