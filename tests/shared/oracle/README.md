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

## Checking complete public functions

Build the [public MPFR comparison](mpfr_public.cpp), the [tangent boundary tests](mpfr_tangent.cpp), and the
[exact remainder tests](mpfr_reductions.cpp) in the same directory.

```sh
cmake --build out/oracle --target ccmath-rigorous-mpfr-public ccmath-rigorous-mpfr-reductions ccmath-rigorous-mpfr-tangent
out/oracle/rigorous/ccmath-rigorous-mpfr-public 2048
out/oracle/rigorous/ccmath-rigorous-mpfr-public 65536 pow
out/oracle/rigorous/ccmath-rigorous-mpfr-public 4096 gamma-bins
out/oracle/rigorous/ccmath-rigorous-mpfr-reductions
out/oracle/rigorous/ccmath-rigorous-mpfr-tangent
```

The first argument is the number of random inputs. You can also specify a function.
For example, use scale for ldexp, scalbn, and scalbln or hypot3 for the three-argument overload of hypot.
The gamma-bins test takes a sample count per interval for tgamma and lgamma on [0.5, 8).

The public tests also check boundary cases in all four rounding modes.
For the [polynomial bounds](../../proofs/README.md#other-polynomial-approximations), see the separate coefficient checks.

## Choosing the inputs

Each function has a default range for float and double. Use `--lo` and `--hi` to set your own range.
If you'd like to sample across powers of two, use `--scale=log` with `--min-exp` and `--max-exp`.

By default, these options apply to every argument. To set a range for one argument, append its index, starting at 0.
For example, with pow, `--lo0` sets the lower bound for the base and `--lo1` sets it for the exponent.

Use `--confine` to skip the usual edge cases or `--allow-duplicates` to keep repeated inputs.
For longer runs, `--progress` shows the estimated time remaining.

For unary functions, use `--type=float` with `--exhaustive` to check every binary32 input in the selected range.
You can also specify a range of bit patterns with --exhaustive-range. For example, `--exhaustive-range=0x00000000:0xffffffff` checks every binary32 bit pattern.

## Directed rounding and vector tests

These tests compare against MPFR in all four rounding modes.

| Target suffix after <code>ccmath-rigorous-mpfr-</code> | Coverage |
| --- | --- |
| [asin](mpfr_asin.cpp) | Inverse sine and cosine at dyadic centers, both sides of rounded index boundaries, endpoints, random inputs and the normal to subnormal transition |
| [atan](mpfr_atan.cpp) | Every table center and boundary, inversions, quadrants, signed zeros, underflow and extreme ratios |
| [small-correction](mpfr_small_correction.cpp) | Both correction directions, all normal exponent bins, subnormal transitions, overflow, flags and errno |
| [small-powers](mpfr_small_powers.cpp) | Integer and fractional powers and the boundaries of the logarithm and exponential tables |
| [user-loops](mpfr_user_loops.cpp) | Ordinary square root and truncating remainder loops, including discarded results, NaN payloads and domain reporting |
| [packed-sqrt](mpfr_packed_sqrt.cpp) | Separate and in-place outputs, alignment offsets, special values in every lane, tails, preserved sticky flags and errno |
| [packed-remainders](mpfr_packed_remainders.cpp) | Exact fmod, remainder and remquo values, quotient parity and signs, input aliasing, exceptional lanes, transitions between kernels and all exponent gaps |

## Reading the results

For each input, we compare your result with MPFR and an [independent reference](references.cpp).
If the references agree, we [use that value](majority.hpp) as the expected result.
If they disagree, we use the value that matches your result. If neither matches, we count a failure.

The histogram shows how far each finite, nonzero result is from the expected value in ULP.
We check zeros, infinities, and NaNs separately. Be sure to check hard_failures as well as max_ulp.

You can save the summary with `--log-output=summary.json`.
If you'd like to update the [ULP tables](../../../docs/ULP_STATUS.md#updating-the-tables), use the measurement script to generate the summaries for each function.

## Thread safety

If MPFR uses process-wide state, the driver limits each process to one worker. You can still run separate tests in parallel.
