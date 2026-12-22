set -euo pipefail

target=$1
target_flags=()
case "$target" in
  arm-linux-gnueabihf) emulator=qemu-arm ;;
  i686-linux-gnu)
    # SSE2 arithmetic still returns floating-point values on the x87 stack.
    emulator=qemu-i386
    target_flags=(-msse2 -mfpmath=sse)
    ;;
  s390x-linux-gnu) emulator=qemu-s390x ;;
  riscv64-linux-gnu) emulator=qemu-riscv64 ;;
  *) exit 2 ;;
esac

compiler="$target-g++"
test "$("$compiler" -dumpmachine)" = "$target"
"$compiler" --version
"$emulator" --version

gtest=/usr/src/googletest/googletest
prefix="$RUNNER_TEMP/ccmath-$target"
flags=(-std=c++17 "${target_flags[@]}" -pthread -Iinclude -Itests/shared -I"$gtest" -I"$gtest/include")
"$compiler" "${flags[@]}" -c "$gtest/src/gtest-all.cc" -o "$prefix-gtest.o"
"$compiler" "${flags[@]}" -c "$gtest/src/gtest_main.cc" -o "$prefix-main.o"

run_suite() {
  local binary=$1
  shift
  "$compiler" "${flags[@]}" "$@" "$prefix-gtest.o" "$prefix-main.o" -o "$binary"
  readelf -h "$binary"
  "$emulator" -L "/usr/$target" "$binary" --gtest_color=no | tee "$binary.log"
}

run_suite "$prefix-support" tests/src/math/internal/support/math_support_test.cpp
grep -F '[       OK ] CcmathInternalSupportTests.MaskHelpersMatchReferenceForAllCounts (' "$prefix-support.log"

run_suite "$prefix-public" .github/ci/builtin_bit_cast_floor.cpp \
  tests/src/math/compare/fpclassify_test.cpp tests/src/math/compare/signbit_test.cpp
for test_name in CcmathCompareTests.Fpclassify CcmathCompareTests.Signbit CcmathCompareTests.SignbitLongDouble; do
  grep -F "[       OK ] $test_name (" "$prefix-public.log"
done

# Poison the platform math headers and check the target object, its
# relocations and the imports of the binary that runs under QEMU.
audit_flags=()
for flag in "${target_flags[@]}"; do
  audit_flags+=("--flag=$flag")
done
NM="$target-nm" OBJDUMP="$target-objdump" QEMU_LD_PREFIX="/usr/$target" \
  python3 tests/independence/check.py --cxx "$compiler" --runner "$emulator" \
    "${audit_flags[@]}" --flag=-ffp-contract=off --flag=-frounding-math \
    --profile default deterministic freestanding disable_fenv --minimal-link
