# Oracle campaigns

Register new oracle executables and their CTest cases in the [campaign registry](../../../cmake/config/OracleCampaignRegistry.cmake). The [rigorous suite](../../rigorous/README.md) configures the backends and writes logs to tests/rigorous/oracle_logs/.

## Measuring ULP error

[mpfr_unary.cpp](mpfr_unary.cpp) compares the selected function and type with a correctly rounded MPFR reference. The default --impl=gen measures the CCMath kernel directly. Select --impl=public for runtime dispatch or --impl=libm for the system math library. The public implementation can depend on the rounding mode, as in the [exp policy](../../../include/ccmath/math/expo/__exp/policy.hpp).

Use --function and --type to choose the measurement. Binary64 runs sample a function-specific domain. For binary32, --exhaustive sweeps all bit patterns or a range selected by --lo and --hi. Use --exhaustive-range=START:END for an inclusive range of decimal or hexadecimal bit patterns.

For sampled runs, --lo and --hi bound the input values. Use --scale=log with --min-exp and --max-exp to sample across binades. Unsuffixed flags apply to all arguments. For pow, --lo0 bounds the base and --min-exp1 bounds the exponent. Use --confine to omit structured edges or --allow-duplicates to skip the default deduplication. The --progress option reports progress, throughput, and ETA to stderr. See the [campaign implementation](mpfr_unary_common.hpp) for the full set of options.

The run output and summary JSON identify the implementation and count finite scored results at 0, 1, 2, 3, 4, or at least 5 ULP. [measure_ulp.sh](../../../tools/measure_ulp.sh) runs the sweep. [ulp_status.py](../../../tools/ulp_status.py) generates the [ULP status report](../../../docs/ULP_STATUS.md) from the summaries.
