#!/usr/bin/env bash
set -euo pipefail

preprocess=("$@")
for index in "${!preprocess[@]}"; do
    case "${preprocess[index]}" in
        -c) preprocess[index]=-E ;;
        -o) preprocess[index+1]=- ;;
    esac
done
macros=$("${preprocess[@]}" -dM)
grep -Fx '#define __STDC_HOSTED__ 0' <<< "$macros"
grep -F '#define CCM_CONFIG_FREESTANDING ' <<< "$macros"
printf '%s\n' "$@" | grep -Fx -- '-DCCM_CONFIG_FREESTANDING'

exec "$@"
