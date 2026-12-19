# Power proof checks

From the repository root, run this command to check that the binary32 and binary64 polynomial proofs match the kernel sources.

```sh
cmake -DSMOKE=ON -P tests/proofs/math/power/polynomial/check.cmake
```

Leave off `-DSMOKE=ON` to also run Gappa and Sollya.
To run the full suite, including the Lean proofs, use the following command instead.

```sh
cmake -P tests/proofs/math/power/check.cmake
```

The ULP bounds cover the exponential polynomial before rounded reconstruction.
They apply to a compiled kernel when its operations follow the non-FMA, round-to-nearest model in the [proof note](../../docs/proofs/power/POW_PROOF.tex).

If you change the coefficients or the order of evaluation, please update both the [proof scripts](../../tools/proofs/) and the note.
The [standalone ULP probe](math/power/pow_accuracy_probe.cpp) runs separately from CTest.
