## Summary

<!-- What changed and why. -->

## How tested

<!-- Which presets and platforms you ran. For numeric changes, the oracle used and the ULP or edge-case results. -->

## Checklist

- [ ] Targets `main` (or a `release/N.x` branch for a backport)
- [ ] Tests added or updated
- [ ] No `<cmath>` include added under `include/`
- [ ] Formatting and lint pass locally

### For numeric or kernel changes

<!-- Delete this block if the PR does not change numeric behavior. -->

- [ ] Standard edge cases and boundaries tested (NaN, signed zero, infinities, domain and range, overflow, underflow, subnormals)
- [ ] Accuracy within the 4 ULP policy, validated against an oracle (MPFR, Sollya, or Gappa) with the source of truth noted
- [ ] Any accuracy or rounding-mode compromise is documented at the function with a `TODO` and a tracking issue
- [ ] The test reaches the changed kernel. For a generic kernel, call it directly when the public function can select a builtin during constant evaluation.
- [ ] Every instantiated type covered (`float` and `double` at a minimum)
- [ ] Approach agreed on the issue for D0/D1 or a numeric-rigor A: area. See [design review](https://github.com/Rinzii/ccmath/blob/main/CONTRIBUTING.md#agree-on-the-approach-first).
