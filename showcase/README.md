# CCMath showcase

Quality comparisons of CCMath against other constexpr math libraries.

## Quick start

```bash
./showcase/run build    # configure + build
./showcase/run all      # full suite, reports in showcase/reports/
```

## CCMath paths under test

| Path                     | What it measures                                                                 |
|--------------------------|----------------------------------------------------------------------------------|
| `ccmath/public_default`  | Production entry point (`ccm::sqrt`, `ccm::sin`)                                 |
| `ccmath/generic_gen`     | Generic kernel (`ccm::_internal::gen::sqrt_gen`, `ccm::_internal::gen::sin_gen`) |
| `ccmath/runtime_rt`      | Runtime dispatcher (`ccm::_internal::rt::sqrt_rt`, `ccm::_internal::rt::sin_rt`) |
| `ccmath/runtime_simd`    | Skipped until the SSE2 and NEON layer exists                                     |
| `ccmath/runtime_builtin` | Direct compiler builtin when available                                           |

## Prerequisites

- CMake 3.18+, Ninja, C++20 compiler
- MPFR and GMP for accuracy executables
- Python 3 for compile probes and the suite orchestrator

## CMake presets

| Preset                         | Use                                         |
|--------------------------------|---------------------------------------------|
| `ninja-clang-release-showcase` | Terminal / CI-style (multi-config Release)  |

```bash
cmake --preset ninja-clang-release-showcase
cmake --build --preset build-ninja-clang-release-showcase
```

## Reports

Output lands under `showcase/reports/` (gitignored):

- `perf/`: Google Benchmark JSON
- `accuracy/`: per-path failure logs
- `compile/`: probe timings and object sizes
- `summary.json`: merged suite output