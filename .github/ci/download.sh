#!/usr/bin/env bash
set -euo pipefail

package=${1:?expected package name}
destination=${2:?expected destination or metadata option}
requested=${3:-}
manifest="$(dirname "$0")/../../tests/cmake/dependencies.txt"

if ! entry=$(awk -v name="$package" -v version="$requested" '
    $1 == name && (version == "" || $2 == version) { print; matches++ }
    END { exit matches != 1 }
' "$manifest"); then
    echo "Expected one download for $package $requested in $manifest" >&2
    exit 1
fi

read -r _ version digest urls <<< "$entry"
if [[ ${#digest} != 64 || $digest == *[!a-f0-9]* || -z $urls ]]; then
    echo "Invalid download entry for $package $version" >&2
    exit 1
fi

read -ra mirrors <<< "${urls//@version@/$version}"
case "$destination" in
    --version) echo "$version"; exit 0 ;;
    --sha256) echo "$digest"; exit 0 ;;
    --url) echo "${mirrors[0]}"; exit 0 ;;
esac

hash=(sha256sum)
if ! command -v sha256sum >/dev/null; then
    hash=(shasum -a 256)
fi

verify() {
    printf '%s  %s\n' "$digest" "$1" | "${hash[@]}" -c -
}

if [[ -s "$destination" ]] && verify "$destination"; then
    exit 0
fi

for url in "${mirrors[@]}"; do
    if curl --proto '=https' --proto-redir '=https' --fail --location --silent --show-error \
        --connect-timeout 10 --speed-limit 1024 --speed-time 30 --max-time 600 \
        --retry 3 --retry-all-errors --retry-max-time 180 \
        --create-dirs --output "$destination.part" "$url" && verify "$destination.part"; then
        mv "$destination.part" "$destination"
        exit 0
    fi
done

echo "Failed to download and verify $package $version" >&2
exit 1
