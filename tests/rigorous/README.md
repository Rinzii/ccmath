# Rigorous tests

Configure with CCMATH_BUILD_TESTS=ON and CCMATH_BUILD_RIGOROUS_TESTS=ON. To include an oracle, enable CCMATH_ENABLE_MPFR_TESTS or CCMATH_ENABLE_COREMATH_TESTS and install the corresponding backend. Run the suite from the built test directory.

```bash
ctest -C Debug -L rigorous --output-on-failure
```

MPFR campaigns cover exceptional inputs and long double behavior. CORE-MATH campaigns cover regular finite inputs under all four IEEE rounding modes. See the [campaign registry](../../cmake/config/OracleCampaignRegistry.cmake) for the cases each test runs.

Add conformance tests in [tests/conformance](../conformance/). Register special builds and module subsets in [CMakeLists.txt](CMakeLists.txt). See the [oracle guide](../shared/oracle/README.md) and [proof checks](../proofs/README.md) for their workflows.
