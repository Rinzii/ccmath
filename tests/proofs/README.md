# Power proof checks

From the repository root, run the smoke check to read the coefficient arrays and check their sizes. Full mode also runs Gappa and Sollya.

```bash
python3 tests/proofs/math/power/proof_freshness_check.py --smoke-only
python3 tests/proofs/math/power/proof_freshness_check.py --full --report /tmp/pow-proof.json
```

The [CMake smoke target](../../cmake/helpers/CcmOptionalTooling.cmake) requires Python 3, Gappa, and Sollya. The [runners](math/power/) read the [shared tables](../../include/ccmath/__internal/support/common_math_constants.hpp) and the coefficients from [pow_impl.hpp](../../include/ccmath/math/power/__pow/pow_impl.hpp) and [powf_impl.hpp](../../include/ccmath/math/power/__pow/powf_impl.hpp).

The ULP bounds cover the exponential polynomial before rounded reconstruction. They apply to a compiled kernel when its operations follow the non-FMA, round-to-nearest model in the [proof note](../../docs/proofs/power/POW_PROOF.tex).

The [standalone ULP probe](math/power/pow_accuracy_probe.cpp) runs separately from CTest.

When coefficients or evaluation order change, update the [proof scripts](../../tools/proofs/) and the note together.
