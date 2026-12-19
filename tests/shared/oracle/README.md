# Oracle campaigns

Our [rigorous tests](../../rigorous/README.md) compare CCMath with independent implementations of the same function.
The [test configuration](../../cmake/OracleCampaignRegistry.cmake) lists the comparisons we run.
By default, CTest writes the logs to rigorous/oracle_logs under the test build directory.

## Measuring ULP error

If you'd like to check a single function, you can also run the [MPFR tests](mpfr_unary.cpp) directly.
For example, let's check the double overload of exp in round-to-nearest mode.

You'll need Ninja and the [dependencies for the MPFR tests](../../rigorous/README.md).
Run these commands from the repository root.

```sh
cmake -S tests -B out/oracle -G Ninja -DCMAKE_BUILD_TYPE=Release -DCCMATH_BUILD_RIGOROUS_TESTS=ON -DCCMATH_ENABLE_MPFR_TESTS=ON
cmake --build out/oracle --target ccmath-rigorous-mpfr-unary
out/oracle/rigorous/ccmath-rigorous-mpfr-unary --function=exp --type=double --rounding-modes=nearest --count=20000
```

By default, this tests the generic kernel (`--impl=gen`).
To check the public function at runtime, use `--impl=public`. You can also test your system's math library with `--impl=libm`.
For some functions, such as [exp](../../../include/ccmath/math/expo/__exp/policy.hpp), the public implementation depends on the rounding mode.

## Choosing the inputs

Each function has a default range for float and double. Use `--lo` and `--hi` to set your own range.
If you'd like to sample across powers of two, use `--scale=log` with `--min-exp` and `--max-exp`.

By default, these options apply to every argument. To set a range for one argument, append its index, starting at 0.
For example, with pow, `--lo0` sets the lower bound for the base and `--lo1` sets it for the exponent.

Use `--confine` to skip the usual edge cases or `--allow-duplicates` to keep repeated inputs.
For longer runs, `--progress` shows the estimated time remaining.

For unary functions, use `--type=float` with `--exhaustive` to check every binary32 input in the selected range.
You can also specify a range of bit patterns with --exhaustive-range. For example, `--exhaustive-range=0x00000000:0xffffffff` checks every binary32 bit pattern.

## Reading the results

For each input, we compare your result with MPFR and an [independent reference](references.cpp).
If the references agree, we [use that value](majority.hpp) as the expected result.
If they disagree, we use the value that matches your result. If neither matches, we count a failure.

The histogram shows how far each finite, nonzero result is from the expected value in ULP.
We check zeros, infinities, and NaNs separately. Be sure to check hard_failures as well as max_ulp.

You can save the summary with `--log-output=summary.json`.
If you'd like to update the [ULP tables](../../../docs/ULP_STATUS.md#updating-the-tables), use the measurement script to generate the summaries for each function.
