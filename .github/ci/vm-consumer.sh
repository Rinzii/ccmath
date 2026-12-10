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
c++ -std=c++17 "$@" -Iinclude .github/ci/builtin_bit_cast_floor.cpp integration/vendored-consumer/main.cpp -o /tmp/ccmath-consumer
/tmp/ccmath-consumer
