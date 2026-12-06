# Power proof checks

From the repository root, check that the binary32 and binary64 polynomial proofs match the kernel sources:

```bash
cmake -DSMOKE=ON -P tests/proofs/math/power/polynomial/check.cmake
```

Omit `-DSMOKE=ON` to also run Gappa and Sollya. For the full power proof suite, including the Lean proofs, run `cmake -P tests/proofs/math/power/check.cmake`.

The ULP bounds cover the exponential polynomial before rounded reconstruction. They apply to a compiled kernel when its operations follow the non-FMA, round-to-nearest model in the [proof note](../../docs/proofs/power/POW_PROOF.tex).

The [standalone ULP probe](math/power/pow_accuracy_probe.cpp) runs separately from CTest.

When coefficients or evaluation order change, update the [proof scripts](../../tools/proofs/) and the note together.
