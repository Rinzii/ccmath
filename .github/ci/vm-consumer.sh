set -eu

guest_os=$1
guest_arch=$2
shift 2

test "$(uname -s)" = "$guest_os"
if [ "$guest_os" = FreeBSD ]; then
  test "$(uname -p)" = "$guest_arch"
else
  test "$(uname -m)" = "$guest_arch"
fi

c++ --version
c++ -std=c++17 "$@" -Iinclude .github/ci/builtin_bit_cast_floor.cpp .github/ci/quality-consumer/main.cpp -o /tmp/ccmath-consumer
/tmp/ccmath-consumer

# On PowerPC, the compiler can use a different helper for binary128 comparisons at -O2.
if [ "$guest_os" = Linux ] && [ "$guest_arch" = ppc64le ]; then
  probe=$(python3 tools/ccmath_sources.py test probe.cpp)
  c++ -std=c++17 -O2 -ffp-contract=off -frounding-math "$@" -Iinclude "$probe" -o /tmp/ccmath-probe
  /tmp/ccmath-probe
fi
