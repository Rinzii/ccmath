# Library comparisons

We compare CCMath with GCEM on accuracy, runtime, and compile time for each [function in the showcase](config/functions.json).

For the [showcase preset](../CMakePresets.json), you'll need CMake, Ninja, Clang with C++20 support, Python 3, MPFR, and GMP.
Run the following commands from the repository root.

```bash
cmake --preset ninja-clang-release-showcase
cmake --build --preset build-ninja-clang-release-showcase
python3 showcase/tools/showcase.py
```

The script writes summary.json and the individual reports to showcase/reports/.

The showcase calls the public `ccm::sqrt` and `ccm::sin` overloads.
Both the runtime and constant-expression compile probes include the public
function headers. All comparison libraries are development dependencies.

The accuracy executable checks each result against MPFR. It also requires
independent agreement with Berkeley SoftFloat for square root and CORE-MATH
for sine. To check just CCMath, run `showcase_accuracy --function=sin --backend=ccmath`
and repeat with `--function=sqrt`. The runtime benchmarks use the same
seed for all competitors and report a missing external library as unavailable.
