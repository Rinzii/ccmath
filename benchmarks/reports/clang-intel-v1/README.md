# CCMath benchmarks

Bencher Intel v1 | LLVM Clang 18.1.3 | cf07725c08b2 | [GitHub Actions run](https://github.com/Rinzii/ccmath/actions/runs/49157681282/attempts/1)

CCMath generic is our worst-case baseline. It implements the full function in software, though individual operations can still use hardware instructions.

## Index

[Methodology](#methodology) | [Runtime](#runtime) | [Detailed workloads](#detailed-workloads) | [Compile-time initialization](#compile-time-initialization) | [MPFR accuracy](#mpfr-accuracy)

| Function | Runtime | Input mixes | Individual workloads | Compile-time initialization | MPFR accuracy |
| --- | --- | --- | --- | --- | --- |
| cbrt | [Common and hard](#runtime-for-cbrt) | [Input mixes](#cbrt-input-mixes) | [Individual workloads](#cbrt-individual-workloads) | [Common and hard](#compile-time-initialization-for-cbrt) | [Powers and roots](#powers-and-roots) |
| copysign | [Common](#runtime-for-copysign) | [Input mixes](#copysign-input-mixes) | [Individual workloads](#copysign-individual-workloads) | [Common](#compile-time-initialization-for-copysign) | [Floating-point manipulation](#floating-point-manipulation) |
| cos | [Common and hard](#runtime-for-cos) | [Input mixes](#cos-input-mixes) | [Individual workloads](#cos-individual-workloads) | [Common and hard](#compile-time-initialization-for-cos) | [Trigonometry](#trigonometry) |
| exp | [Common and hard](#runtime-for-exp) | [Input mixes](#exp-input-mixes) | [Individual workloads](#exp-individual-workloads) | [Common and hard](#compile-time-initialization-for-exp) | [Exponentials and logarithms](#exponentials-and-logarithms) |
| exp2 | [Common and hard](#runtime-for-exp2) | [Input mixes](#exp2-input-mixes) | [Individual workloads](#exp2-individual-workloads) | [Common and hard](#compile-time-initialization-for-exp2) | [Exponentials and logarithms](#exponentials-and-logarithms) |
| expm1 | [Common and hard](#runtime-for-expm1) | [Input mixes](#expm1-input-mixes) | [Individual workloads](#expm1-individual-workloads) | [Common and hard](#compile-time-initialization-for-expm1) | [Exponentials and logarithms](#exponentials-and-logarithms) |
| floor | [Common](#runtime-for-floor) | [Input mixes](#floor-input-mixes) | [Individual workloads](#floor-individual-workloads) | [Common](#compile-time-initialization-for-floor) | [Rounding](#rounding) |
| fmod | [Common](#runtime-for-fmod) | [Input mixes](#fmod-input-mixes) | [Individual workloads](#fmod-individual-workloads) | [Common](#compile-time-initialization-for-fmod) | [Basic operations](#basic-operations) |
| hypot | [Common and hard](#runtime-for-hypot) | [Input mixes](#hypot-input-mixes) | [Individual workloads](#hypot-individual-workloads) | [Common and hard](#compile-time-initialization-for-hypot) | [Powers and roots](#powers-and-roots) |
| log | [Common and hard](#runtime-for-log) | [Input mixes](#log-input-mixes) | [Individual workloads](#log-individual-workloads) | [Common and hard](#compile-time-initialization-for-log) | [Exponentials and logarithms](#exponentials-and-logarithms) |
| log10 | [Common and hard](#runtime-for-log10) | [Input mixes](#log10-input-mixes) | [Individual workloads](#log10-individual-workloads) | [Common and hard](#compile-time-initialization-for-log10) | [Exponentials and logarithms](#exponentials-and-logarithms) |
| log1p | [Common and hard](#runtime-for-log1p) | [Input mixes](#log1p-input-mixes) | [Individual workloads](#log1p-individual-workloads) | [Common and hard](#compile-time-initialization-for-log1p) | [Exponentials and logarithms](#exponentials-and-logarithms) |
| log2 | [Common and hard](#runtime-for-log2) | [Input mixes](#log2-input-mixes) | [Individual workloads](#log2-individual-workloads) | [Common and hard](#compile-time-initialization-for-log2) | [Exponentials and logarithms](#exponentials-and-logarithms) |
| logb | [Common](#runtime-for-logb) | [Input mixes](#logb-input-mixes) | [Individual workloads](#logb-individual-workloads) | [Common](#compile-time-initialization-for-logb) | - |
| pow | [Common and hard](#runtime-for-pow) | [Mixes, squares and roots](#pow-input-mixes) | [Individual workloads](#pow-individual-workloads) | [Common and hard](#compile-time-initialization-for-pow) | [Powers and roots](#powers-and-roots) |
| sin | [Common and hard](#runtime-for-sin) | [Input mixes](#sin-input-mixes) | [Individual workloads](#sin-individual-workloads) | [Common and hard](#compile-time-initialization-for-sin) | [Trigonometry](#trigonometry) |
| sqrt | [Common and hard](#runtime-for-sqrt) | [Input mixes](#sqrt-input-mixes) | [Individual workloads](#sqrt-individual-workloads) | [Common and hard](#compile-time-initialization-for-sqrt) | [Powers and roots](#powers-and-roots) |
| tan | [Common and hard](#runtime-for-tan) | [Input mixes](#tan-input-mixes) | [Individual workloads](#tan-individual-workloads) | [Common and hard](#compile-time-initialization-for-tan) | [Trigonometry](#trigonometry) |
| trunc | [Common](#runtime-for-trunc) | [Input mixes](#trunc-input-mixes) | [Individual workloads](#trunc-individual-workloads) | [Common](#compile-time-initialization-for-trunc) | [Rounding](#rounding) |

## Runtime

![Runtime means](runtime-means.png)

## Compile-time initialization

![Compile-time initialization means](constant-initialization-means.png)

## Methodology

**Inputs**

We give each implementation the same 4,096 inputs per overload and input set.
Common inputs sample each argument's range uniformly. Hard inputs stress cases like large angles for sin or subnormals for sqrt.
We hash the overload name with SHA-256 after adding _hard for Hard. Python Random takes the first 8 bytes in little-endian order.
The original abs, fdim, fma, sqrt, and trunc Common sets use seeds 2026120500 through 2026120504 in that order.

**Runtime**

We load inputs before timing. Google Benchmark uses a 10 ms warmup target and a 50 ms timing target.
It shuffles nine wall-time repetitions with a separate seed from std::random_device.
Bars show the mean. Whiskers show one sample standard deviation on either side.
Ratios compare each implementation with CCMath generic on the same workload in the same batch.
Function charts divide the batch mean and standard deviation by the input count to show nanoseconds per call.
The summary shows nanoseconds per batch. GCEM ratios use CCMath generic from GCEM's own batch.

**Paired workloads**

GitHub runner | Native Linux x64 | clang 18.1.3 | AMD EPYC 7763 64-Core Processor
Each binary64 workload runs in 72 paired rounds with at least 262,144 calls per timed batch. Each implementation gets the same inputs and warmup. All call orders occur equally often.
Bars show median nanoseconds per call. The 95% intervals use 10,000 paired bootstrap samples. Percentages use the other library's median as the denominator. These timings are separate from the summary means.

**Constant initialization**

We time 64 constexpr initializers with the same compiler flags. A no-math control measures compiler overhead.
Common literals are evenly spaced. Hard literals use fixed patterns or a Python Random seed of overload_name:index.
We do one untimed compile per case. Then we time seven more and reverse the run order each round.

**Accuracy**

We raise MPFR precision until the lower and upper bounds round to the same value in the result type (nearest-even).
We report P99 and maximum ULP distance for finite results. We count nonfinite mismatches separately.

## Runtime by function

### Runtime for cbrt

![Runtime for cbrt, common and hard inputs by overload](runtime/cbrt.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a2711a-473a-70e7-a083-f860b9f0d417), [2](https://bencher.dev/console/projects/ccmath/reports/01a2712c-f7fc-70cd-8049-d922e26b7b9f), [3](https://bencher.dev/console/projects/ccmath/reports/01a27120-d117-739e-8b91-ac828536c483), [4](https://bencher.dev/console/projects/ccmath/reports/01a2712e-99f1-738f-b4ff-6cdd740c33c8)

[Back to top](#ccmath-benchmarks)

### Runtime for copysign

![Runtime for copysign, common inputs by overload](runtime/copysign.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a2711a-473a-70e7-a083-f860b9f0d417), [2](https://bencher.dev/console/projects/ccmath/reports/01a27133-0aa6-7200-8af3-372b2c0595f9), [3](https://bencher.dev/console/projects/ccmath/reports/01a27120-d117-739e-8b91-ac828536c483), [4](https://bencher.dev/console/projects/ccmath/reports/01a27134-3724-7784-b316-a48c2de8ef2c)

[Back to top](#ccmath-benchmarks)

### Runtime for cos

![Runtime for cos, common and hard inputs by overload](runtime/cos.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a2711a-473a-70e7-a083-f860b9f0d417), [2](https://bencher.dev/console/projects/ccmath/reports/01a27133-0aa6-7200-8af3-372b2c0595f9), [3](https://bencher.dev/console/projects/ccmath/reports/01a2712c-f7fc-70cd-8049-d922e26b7b9f), [4](https://bencher.dev/console/projects/ccmath/reports/01a27137-fc0a-70b8-9ed6-7cbbd91cabee), [5](https://bencher.dev/console/projects/ccmath/reports/01a27122-751e-779a-8333-64422e20b136), [6](https://bencher.dev/console/projects/ccmath/reports/01a27134-3724-7784-b316-a48c2de8ef2c), [7](https://bencher.dev/console/projects/ccmath/reports/01a2712e-99f1-738f-b4ff-6cdd740c33c8)

[Back to top](#ccmath-benchmarks)

### Runtime for exp

![Runtime for exp, common and hard inputs by overload](runtime/exp.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a2711a-473a-70e7-a083-f860b9f0d417), [2](https://bencher.dev/console/projects/ccmath/reports/01a27133-0aa6-7200-8af3-372b2c0595f9), [3](https://bencher.dev/console/projects/ccmath/reports/01a2712c-f7fc-70cd-8049-d922e26b7b9f), [4](https://bencher.dev/console/projects/ccmath/reports/01a27137-fc0a-70b8-9ed6-7cbbd91cabee), [5](https://bencher.dev/console/projects/ccmath/reports/01a27122-751e-779a-8333-64422e20b136), [6](https://bencher.dev/console/projects/ccmath/reports/01a27134-3724-7784-b316-a48c2de8ef2c), [7](https://bencher.dev/console/projects/ccmath/reports/01a2712e-99f1-738f-b4ff-6cdd740c33c8)

[Back to top](#ccmath-benchmarks)

### Runtime for exp2

![Runtime for exp2, common and hard inputs by overload](runtime/exp2.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a2711a-473a-70e7-a083-f860b9f0d417), [2](https://bencher.dev/console/projects/ccmath/reports/01a2712c-f7fc-70cd-8049-d922e26b7b9f), [3](https://bencher.dev/console/projects/ccmath/reports/01a27122-751e-779a-8333-64422e20b136), [4](https://bencher.dev/console/projects/ccmath/reports/01a2712e-99f1-738f-b4ff-6cdd740c33c8)

[Back to top](#ccmath-benchmarks)

### Runtime for expm1

![Runtime for expm1, common and hard inputs by overload](runtime/expm1.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a2711a-473a-70e7-a083-f860b9f0d417), [2](https://bencher.dev/console/projects/ccmath/reports/01a27133-0aa6-7200-8af3-372b2c0595f9), [3](https://bencher.dev/console/projects/ccmath/reports/01a2712c-f7fc-70cd-8049-d922e26b7b9f), [4](https://bencher.dev/console/projects/ccmath/reports/01a27137-fc0a-70b8-9ed6-7cbbd91cabee), [5](https://bencher.dev/console/projects/ccmath/reports/01a27122-751e-779a-8333-64422e20b136), [6](https://bencher.dev/console/projects/ccmath/reports/01a27134-3724-7784-b316-a48c2de8ef2c), [7](https://bencher.dev/console/projects/ccmath/reports/01a27130-3bd6-716a-bbb4-5ed2709b09b4)

[Back to top](#ccmath-benchmarks)

### Runtime for floor

![Runtime for floor, common inputs by overload](runtime/floor.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a2711b-e8f3-75e8-959b-5c8758a295f5), [2](https://bencher.dev/console/projects/ccmath/reports/01a27133-0aa6-7200-8af3-372b2c0595f9), [3](https://bencher.dev/console/projects/ccmath/reports/01a27122-751e-779a-8333-64422e20b136), [4](https://bencher.dev/console/projects/ccmath/reports/01a27134-3724-7784-b316-a48c2de8ef2c)

[Back to top](#ccmath-benchmarks)

### Runtime for fmod

![Runtime for fmod, common inputs by overload](runtime/fmod.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a2711b-e8f3-75e8-959b-5c8758a295f5), [2](https://bencher.dev/console/projects/ccmath/reports/01a27133-0aa6-7200-8af3-372b2c0595f9), [3](https://bencher.dev/console/projects/ccmath/reports/01a27122-751e-779a-8333-64422e20b136), [4](https://bencher.dev/console/projects/ccmath/reports/01a27134-3724-7784-b316-a48c2de8ef2c)

[Back to top](#ccmath-benchmarks)

### Runtime for hypot

![Runtime for hypot, common and hard inputs by overload](runtime/hypot.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a2711b-e8f3-75e8-959b-5c8758a295f5), [2](https://bencher.dev/console/projects/ccmath/reports/01a27133-0aa6-7200-8af3-372b2c0595f9), [3](https://bencher.dev/console/projects/ccmath/reports/01a2712c-f7fc-70cd-8049-d922e26b7b9f), [4](https://bencher.dev/console/projects/ccmath/reports/01a27137-fc0a-70b8-9ed6-7cbbd91cabee), [5](https://bencher.dev/console/projects/ccmath/reports/01a27122-751e-779a-8333-64422e20b136), [6](https://bencher.dev/console/projects/ccmath/reports/01a27134-3724-7784-b316-a48c2de8ef2c), [7](https://bencher.dev/console/projects/ccmath/reports/01a27130-3bd6-716a-bbb4-5ed2709b09b4)

[Back to top](#ccmath-benchmarks)

### Runtime for log

![Runtime for log, common and hard inputs by overload](runtime/log.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a2711d-8b75-710c-97ad-4c5bc3598dfa), [2](https://bencher.dev/console/projects/ccmath/reports/01a27133-0aa6-7200-8af3-372b2c0595f9), [3](https://bencher.dev/console/projects/ccmath/reports/01a2712e-99f1-738f-b4ff-6cdd740c33c8), [4](https://bencher.dev/console/projects/ccmath/reports/01a27137-fc0a-70b8-9ed6-7cbbd91cabee), [5](https://bencher.dev/console/projects/ccmath/reports/01a27124-16c1-7304-8ef2-429583e65680), [6](https://bencher.dev/console/projects/ccmath/reports/01a27135-636b-76f6-9a03-ee4c2a04ff09), [7](https://bencher.dev/console/projects/ccmath/reports/01a27130-3bd6-716a-bbb4-5ed2709b09b4)

[Back to top](#ccmath-benchmarks)

### Runtime for log10

![Runtime for log10, common and hard inputs by overload](runtime/log10.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a2711d-8b75-710c-97ad-4c5bc3598dfa), [2](https://bencher.dev/console/projects/ccmath/reports/01a27133-0aa6-7200-8af3-372b2c0595f9), [3](https://bencher.dev/console/projects/ccmath/reports/01a2712c-f7fc-70cd-8049-d922e26b7b9f), [4](https://bencher.dev/console/projects/ccmath/reports/01a27137-fc0a-70b8-9ed6-7cbbd91cabee), [5](https://bencher.dev/console/projects/ccmath/reports/01a27124-16c1-7304-8ef2-429583e65680), [6](https://bencher.dev/console/projects/ccmath/reports/01a27135-636b-76f6-9a03-ee4c2a04ff09), [7](https://bencher.dev/console/projects/ccmath/reports/01a27130-3bd6-716a-bbb4-5ed2709b09b4)

[Back to top](#ccmath-benchmarks)

### Runtime for log1p

![Runtime for log1p, common and hard inputs by overload](runtime/log1p.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a2711d-8b75-710c-97ad-4c5bc3598dfa), [2](https://bencher.dev/console/projects/ccmath/reports/01a27133-0aa6-7200-8af3-372b2c0595f9), [3](https://bencher.dev/console/projects/ccmath/reports/01a2712c-f7fc-70cd-8049-d922e26b7b9f), [4](https://bencher.dev/console/projects/ccmath/reports/01a27137-fc0a-70b8-9ed6-7cbbd91cabee), [5](https://bencher.dev/console/projects/ccmath/reports/01a27124-16c1-7304-8ef2-429583e65680), [6](https://bencher.dev/console/projects/ccmath/reports/01a27135-636b-76f6-9a03-ee4c2a04ff09), [7](https://bencher.dev/console/projects/ccmath/reports/01a27130-3bd6-716a-bbb4-5ed2709b09b4)

[Back to top](#ccmath-benchmarks)

### Runtime for log2

![Runtime for log2, common and hard inputs by overload](runtime/log2.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a2711d-8b75-710c-97ad-4c5bc3598dfa), [2](https://bencher.dev/console/projects/ccmath/reports/01a27133-0aa6-7200-8af3-372b2c0595f9), [3](https://bencher.dev/console/projects/ccmath/reports/01a2712e-99f1-738f-b4ff-6cdd740c33c8), [4](https://bencher.dev/console/projects/ccmath/reports/01a27137-fc0a-70b8-9ed6-7cbbd91cabee), [5](https://bencher.dev/console/projects/ccmath/reports/01a27124-16c1-7304-8ef2-429583e65680), [6](https://bencher.dev/console/projects/ccmath/reports/01a27135-636b-76f6-9a03-ee4c2a04ff09), [7](https://bencher.dev/console/projects/ccmath/reports/01a27130-3bd6-716a-bbb4-5ed2709b09b4)

[Back to top](#ccmath-benchmarks)

### Runtime for logb

![Runtime for logb, common inputs by overload](runtime/logb.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a2711d-8b75-710c-97ad-4c5bc3598dfa), [2](https://bencher.dev/console/projects/ccmath/reports/01a27124-16c1-7304-8ef2-429583e65680)

[Back to top](#ccmath-benchmarks)

### Runtime for pow

![Runtime for pow, common and hard inputs by overload](runtime/pow.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a2711f-2ea1-7603-9630-b28e4ab87007), [2](https://bencher.dev/console/projects/ccmath/reports/01a27133-0aa6-7200-8af3-372b2c0595f9), [3](https://bencher.dev/console/projects/ccmath/reports/01a2712e-99f1-738f-b4ff-6cdd740c33c8), [4](https://bencher.dev/console/projects/ccmath/reports/01a27137-fc0a-70b8-9ed6-7cbbd91cabee), [5](https://bencher.dev/console/projects/ccmath/reports/01a27124-16c1-7304-8ef2-429583e65680), [6](https://bencher.dev/console/projects/ccmath/reports/01a27135-636b-76f6-9a03-ee4c2a04ff09), [7](https://bencher.dev/console/projects/ccmath/reports/01a27130-3bd6-716a-bbb4-5ed2709b09b4), [8](https://bencher.dev/console/projects/ccmath/reports/01a27139-27cf-75fa-99f9-347d8743f2b3)

[Back to top](#ccmath-benchmarks)

### Runtime for sin

![Runtime for sin, common and hard inputs by overload](runtime/sin.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a27120-d117-739e-8b91-ac828536c483), [2](https://bencher.dev/console/projects/ccmath/reports/01a27134-3724-7784-b316-a48c2de8ef2c), [3](https://bencher.dev/console/projects/ccmath/reports/01a2712e-99f1-738f-b4ff-6cdd740c33c8), [4](https://bencher.dev/console/projects/ccmath/reports/01a27137-fc0a-70b8-9ed6-7cbbd91cabee), [5](https://bencher.dev/console/projects/ccmath/reports/01a27125-b909-719d-93a4-5ba664d87838), [6](https://bencher.dev/console/projects/ccmath/reports/01a27135-636b-76f6-9a03-ee4c2a04ff09), [7](https://bencher.dev/console/projects/ccmath/reports/01a27130-3bd6-716a-bbb4-5ed2709b09b4), [8](https://bencher.dev/console/projects/ccmath/reports/01a27139-27cf-75fa-99f9-347d8743f2b3)

[Back to top](#ccmath-benchmarks)

### Runtime for sqrt

![Runtime for sqrt, common and hard inputs by overload](runtime/sqrt.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a27120-d117-739e-8b91-ac828536c483), [2](https://bencher.dev/console/projects/ccmath/reports/01a27134-3724-7784-b316-a48c2de8ef2c), [3](https://bencher.dev/console/projects/ccmath/reports/01a2712e-99f1-738f-b4ff-6cdd740c33c8), [4](https://bencher.dev/console/projects/ccmath/reports/01a27137-fc0a-70b8-9ed6-7cbbd91cabee), [5](https://bencher.dev/console/projects/ccmath/reports/01a27125-b909-719d-93a4-5ba664d87838), [6](https://bencher.dev/console/projects/ccmath/reports/01a27135-636b-76f6-9a03-ee4c2a04ff09), [7](https://bencher.dev/console/projects/ccmath/reports/01a27130-3bd6-716a-bbb4-5ed2709b09b4), [8](https://bencher.dev/console/projects/ccmath/reports/01a27139-27cf-75fa-99f9-347d8743f2b3)

[Back to top](#ccmath-benchmarks)

### Runtime for tan

![Runtime for tan, common and hard inputs by overload](runtime/tan.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a27120-d117-739e-8b91-ac828536c483), [2](https://bencher.dev/console/projects/ccmath/reports/01a27134-3724-7784-b316-a48c2de8ef2c), [3](https://bencher.dev/console/projects/ccmath/reports/01a2712e-99f1-738f-b4ff-6cdd740c33c8), [4](https://bencher.dev/console/projects/ccmath/reports/01a27137-fc0a-70b8-9ed6-7cbbd91cabee), [5](https://bencher.dev/console/projects/ccmath/reports/01a27125-b909-719d-93a4-5ba664d87838), [6](https://bencher.dev/console/projects/ccmath/reports/01a27135-636b-76f6-9a03-ee4c2a04ff09), [7](https://bencher.dev/console/projects/ccmath/reports/01a27130-3bd6-716a-bbb4-5ed2709b09b4), [8](https://bencher.dev/console/projects/ccmath/reports/01a27139-27cf-75fa-99f9-347d8743f2b3)

[Back to top](#ccmath-benchmarks)

### Runtime for trunc

![Runtime for trunc, common inputs by overload](runtime/trunc.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a27120-d117-739e-8b91-ac828536c483), [2](https://bencher.dev/console/projects/ccmath/reports/01a27134-3724-7784-b316-a48c2de8ef2c), [3](https://bencher.dev/console/projects/ccmath/reports/01a27125-b909-719d-93a4-5ba664d87838), [4](https://bencher.dev/console/projects/ccmath/reports/01a27135-636b-76f6-9a03-ee4c2a04ff09)

[Back to top](#ccmath-benchmarks)

## Detailed workloads

### Detailed cbrt workloads

[Source timings (CSV)](profiles/cbrt/timings.csv)

Inputs of both signs include exact integer cubes and their immediate neighbors. The extremes cover subnormals and both ends of the normal range.

#### cbrt input mixes

The common mix gives equal weight to magnitude below 1, moderate values, exact cubes and powers of two. The 2% mix uses 98% magnitude below 1, 1% moderate values and 1% exact cubes. Grouped and shuffled use the same inputs, with 50% magnitude below 1, 25% moderate values and 25% exact cubes.

![cbrt runtime for Common mix, 2% alternate, Grouped control, Shuffled control](profiles/cbrt/mixes.png)

[Back to top](#ccmath-benchmarks)

#### cbrt individual workloads

The hard mix shuffles the inputs from all four hard workloads together.

![cbrt runtime for Magnitude below 1, Moderate values, Exact cubes, Powers of two, Hard mix, Near cubes, Subnormal inputs, Smallest normals, Largest normals](profiles/cbrt/diagnostics.png)

[Back to top](#ccmath-benchmarks)

### Detailed copysign workloads

[Source timings (CSV)](profiles/copysign/timings.csv)

The sign donor can preserve or reverse the original sign. The boundary cases include signed zeros in either position and extreme magnitudes.

#### copysign input mixes

The common mix gives equal weight to positive sign, negative sign, matching signs and opposite signs. The 2% mix uses 98% positive sign, 1% negative sign and 1% matching signs. Grouped and shuffled use the same inputs, with 50% positive sign, 25% negative sign and 25% matching signs.

![copysign runtime for Common mix, 2% alternate, Grouped control, Shuffled control](profiles/copysign/mixes.png)

[Back to top](#ccmath-benchmarks)

#### copysign individual workloads

The hard mix shuffles the inputs from all four hard workloads together.

![copysign runtime for Positive sign, Negative sign, Matching signs, Opposite signs, Hard mix, Signed zero donor, Zero magnitude, Subnormal values, Largest normals](profiles/copysign/diagnostics.png)

[Back to top](#ccmath-benchmarks)

### Detailed cos workloads

[Source timings (CSV)](profiles/cos/timings.csv)

Angles in radians range from tiny inputs to large arguments requiring range reduction. We also sample neighbors of multiples of pi and odd multiples of pi/2.

#### cos input mixes

The common mix gives equal weight to small angles, within pi/4, one turn and many turns. The 2% mix uses 98% small angles, 1% within pi/4 and 1% one turn. Grouped and shuffled use the same inputs, with 50% small angles, 25% within pi/4 and 25% one turn.

![cos runtime for Common mix, 2% alternate, Grouped control, Shuffled control](profiles/cos/mixes.png)

[Back to top](#ccmath-benchmarks)

#### cos individual workloads

The hard mix shuffles the inputs from all four hard workloads together.

![cos runtime for Small angles, Within pi/4, One turn, Many turns, Hard mix, Near k pi, Near odd pi/2, Huge angles, Tiny angles](profiles/cos/diagnostics.png)

[Back to top](#ccmath-benchmarks)

### Detailed exp workloads

[Source timings (CSV)](profiles/exp/timings.csv)

Decay and growth cover opposite signs. Hard inputs include half steps in the binary exponent, subnormal results, and the approach to overflow.

#### exp input mixes

The common mix gives equal weight to inside (-1, 1), decay, growth and multiples of ln 2. The 2% mix uses 98% inside (-1, 1), 1% decay and 1% growth. Grouped and shuffled use the same inputs, with 50% inside (-1, 1), 25% decay and 25% growth.

![exp runtime for Common mix, 2% alternate, Grouped control, Shuffled control](profiles/exp/mixes.png)

[Back to top](#ccmath-benchmarks)

#### exp individual workloads

The hard mix shuffles the inputs from all four hard workloads together.

![exp runtime for Inside (-1, 1), Decay, Growth, Multiples of ln 2, Hard mix, Near zero, Half-step neighbors, Near overflow, Subnormal results](profiles/exp/diagnostics.png)

[Back to top](#ccmath-benchmarks)

### Detailed exp2 workloads

[Source timings (CSV)](profiles/exp2/timings.csv)

Decay and growth cover opposite signs. Hard inputs include half steps in the binary exponent, subnormal results, and the approach to overflow.

#### exp2 input mixes

The common mix gives equal weight to inside (-1, 1), decay, growth and integer exponents. The 2% mix uses 98% inside (-1, 1), 1% decay and 1% growth. Grouped and shuffled use the same inputs, with 50% inside (-1, 1), 25% decay and 25% growth.

![exp2 runtime for Common mix, 2% alternate, Grouped control, Shuffled control](profiles/exp2/mixes.png)

[Back to top](#ccmath-benchmarks)

#### exp2 individual workloads

The hard mix shuffles the inputs from all four hard workloads together.

![exp2 runtime for Inside (-1, 1), Decay, Growth, Integer exponents, Hard mix, Near zero, Half-step neighbors, Near overflow, Subnormal results](profiles/exp2/diagnostics.png)

[Back to top](#ccmath-benchmarks)

### Detailed expm1 workloads

[Source timings (CSV)](profiles/expm1/timings.csv)

Small changes stress cancellation. The negative tail straddles the point where the result rounds to -1.

#### expm1 input mixes

The common mix gives equal weight to inside (-1, 1), decay, growth and multiples of ln 2. The 2% mix uses 98% inside (-1, 1), 1% decay and 1% growth. Grouped and shuffled use the same inputs, with 50% inside (-1, 1), 25% decay and 25% growth.

![expm1 runtime for Common mix, 2% alternate, Grouped control, Shuffled control](profiles/expm1/mixes.png)

[Back to top](#ccmath-benchmarks)

#### expm1 individual workloads

The hard mix shuffles the inputs from all four hard workloads together.

![expm1 runtime for Inside (-1, 1), Decay, Growth, Multiples of ln 2, Hard mix, Near zero, Half-step neighbors, Near overflow, Rounding to -1](profiles/expm1/diagnostics.png)

[Back to top](#ccmath-benchmarks)

### Detailed floor workloads

[Source timings (CSV)](profiles/floor/timings.csv)

Signed fractions, whole numbers, and half integers cover common rounding cases. The hard sets include adjacent values around integers and the loss of fractional bits at 2^52.

#### floor input mixes

The common mix gives equal weight to positive fractions, negative fractions, whole numbers and half integers. The 2% mix uses 98% positive fractions, 1% negative fractions and 1% whole numbers. Grouped and shuffled use the same inputs, with 50% positive fractions, 25% negative fractions and 25% whole numbers.

![floor runtime for Common mix, 2% alternate, Grouped control, Shuffled control](profiles/floor/mixes.png)

[Back to top](#ccmath-benchmarks)

#### floor individual workloads

The hard mix shuffles the inputs from all four hard workloads together.

![floor runtime for Positive fractions, Negative fractions, Whole numbers, Half integers, Hard mix, Near integers, Inside (-1, 1), Around 2^52, Subnormal inputs](profiles/floor/diagnostics.png)

[Back to top](#ccmath-benchmarks)

### Detailed fmod workloads

[Source timings (CSV)](profiles/fmod/timings.csv)

The exact multiples use integer operands. Their neighbors straddle a change in quotient, while large exponent gaps require more reduction.

#### fmod input mixes

The common mix gives equal weight to smaller dividend, unit period, exact multiples and mixed signs. The 2% mix uses 98% smaller dividend, 1% unit period and 1% exact multiples. Grouped and shuffled use the same inputs, with 50% smaller dividend, 25% unit period and 25% exact multiples.

![fmod runtime for Common mix, 2% alternate, Grouped control, Shuffled control](profiles/fmod/mixes.png)

[Back to top](#ccmath-benchmarks)

#### fmod individual workloads

The hard mix shuffles the inputs from all four hard workloads together.

![fmod runtime for Smaller dividend, Unit period, Exact multiples, Mixed signs, Hard mix, Near multiples, Near equal size, Wide exponent gap, Subnormal operands](profiles/fmod/diagnostics.png)

[Back to top](#ccmath-benchmarks)

### Detailed hypot workloads

[Source timings (CSV)](profiles/hypot/timings.csv)

The vectors include axis points and scaled 3-4-5 triangles. The hard cases test disparate lengths and magnitudes where direct squaring underflows or overflows.

#### hypot input mixes

The common mix gives equal weight to signed vectors, equal magnitudes, 3-4-5 triangles and on an axis. The 2% mix uses 98% signed vectors, 1% equal magnitudes and 1% 3-4-5 triangles. Grouped and shuffled use the same inputs, with 50% signed vectors, 25% equal magnitudes and 25% 3-4-5 triangles.

![hypot runtime for Common mix, 2% alternate, Grouped control, Shuffled control](profiles/hypot/mixes.png)

[Back to top](#ccmath-benchmarks)

#### hypot individual workloads

The hard mix shuffles the inputs from all four hard workloads together.

![hypot runtime for Signed vectors, Equal magnitudes, 3-4-5 triangles, On an axis, Hard mix, Wide exponent gap, Near equal size, Subnormal operands, Large operands](profiles/hypot/diagnostics.png)

[Back to top](#ccmath-benchmarks)

### Detailed log workloads

[Source timings (CSV)](profiles/log/timings.csv)

Positive inputs span the binary64 exponent range. The hard cases include values near one and immediate neighbors of the sampled powers.

#### log input mixes

The common mix gives equal weight to fractions, moderate values, powers of two and wide exponents. The 2% mix uses 98% fractions, 1% moderate values and 1% powers of two. Grouped and shuffled use the same inputs, with 50% fractions, 25% moderate values and 25% powers of two.

![log runtime for Common mix, 2% alternate, Grouped control, Shuffled control](profiles/log/mixes.png)

[Back to top](#ccmath-benchmarks)

#### log individual workloads

The hard mix shuffles the inputs from all four hard workloads together.

![log runtime for Fractions, Moderate values, Powers of two, Wide exponents, Hard mix, Magnitude near 1, Near powers of two, Subnormal inputs, Largest normals](profiles/log/diagnostics.png)

[Back to top](#ccmath-benchmarks)

### Detailed log10 workloads

[Source timings (CSV)](profiles/log10/timings.csv)

Positive inputs span the binary64 exponent range. The hard cases include values near one and immediate neighbors of the sampled powers.

#### log10 input mixes

The common mix gives equal weight to fractions, moderate values, powers of ten and wide exponents. The 2% mix uses 98% fractions, 1% moderate values and 1% powers of ten. Grouped and shuffled use the same inputs, with 50% fractions, 25% moderate values and 25% powers of ten.

![log10 runtime for Common mix, 2% alternate, Grouped control, Shuffled control](profiles/log10/mixes.png)

[Back to top](#ccmath-benchmarks)

#### log10 individual workloads

The hard mix shuffles the inputs from all four hard workloads together.

![log10 runtime for Fractions, Moderate values, Powers of ten, Wide exponents, Hard mix, Magnitude near 1, Near powers of ten, Subnormal inputs, Largest normals](profiles/log10/diagnostics.png)

[Back to top](#ccmath-benchmarks)

### Detailed log1p workloads

[Source timings (CSV)](profiles/log1p/timings.csv)

The changes include values for which 1+x is a power of two. The hard cases approach -1 or lose a term when forming 1+x.

#### log1p input mixes

The common mix gives equal weight to negative changes, positive changes, small changes and 1+x powers of two. The 2% mix uses 98% negative changes, 1% positive changes and 1% small changes. Grouped and shuffled use the same inputs, with 50% negative changes, 25% positive changes and 25% small changes.

![log1p runtime for Common mix, 2% alternate, Grouped control, Shuffled control](profiles/log1p/mixes.png)

[Back to top](#ccmath-benchmarks)

#### log1p individual workloads

The hard mix shuffles the inputs from all four hard workloads together.

![log1p runtime for Negative changes, Positive changes, Small changes, 1+x powers of two, Hard mix, Just above -1, Rounding 1+x to 1, Subnormal changes, Loss of the +1](profiles/log1p/diagnostics.png)

[Back to top](#ccmath-benchmarks)

### Detailed log2 workloads

[Source timings (CSV)](profiles/log2/timings.csv)

Positive inputs span the binary64 exponent range. The hard cases include values near one and immediate neighbors of the sampled powers.

#### log2 input mixes

The common mix gives equal weight to fractions, moderate values, powers of two and wide exponents. The 2% mix uses 98% fractions, 1% moderate values and 1% powers of two. Grouped and shuffled use the same inputs, with 50% fractions, 25% moderate values and 25% powers of two.

![log2 runtime for Common mix, 2% alternate, Grouped control, Shuffled control](profiles/log2/mixes.png)

[Back to top](#ccmath-benchmarks)

#### log2 individual workloads

The hard mix shuffles the inputs from all four hard workloads together.

![log2 runtime for Fractions, Moderate values, Powers of two, Wide exponents, Hard mix, Magnitude near 1, Near powers of two, Subnormal inputs, Largest normals](profiles/log2/diagnostics.png)

[Back to top](#ccmath-benchmarks)

### Detailed logb workloads

[Source timings (CSV)](profiles/logb/timings.csv)

We extract exponents from both signs. Adjacent values around powers of two cross exponent boundaries and subnormal inputs require normalization.

#### logb input mixes

The common mix gives equal weight to fractions, moderate values, powers of two and wide exponents. The 2% mix uses 98% fractions, 1% moderate values and 1% powers of two. Grouped and shuffled use the same inputs, with 50% fractions, 25% moderate values and 25% powers of two.

![logb runtime for Common mix, 2% alternate, Grouped control, Shuffled control](profiles/logb/mixes.png)

[Back to top](#ccmath-benchmarks)

#### logb individual workloads

The hard mix shuffles the inputs from all four hard workloads together.

![logb runtime for Fractions, Moderate values, Powers of two, Wide exponents, Hard mix, Magnitude near 1, Near powers of two, Subnormal inputs, Largest normals](profiles/logb/diagnostics.png)

[Back to top](#ccmath-benchmarks)

### Detailed pow workloads

[Source timings (CSV)](profiles/pow/timings.csv)

#### pow input mixes

The repository mix gives equal weight to the four repository workloads. The noninteger mix uses 50% ordinary inputs, 25% wide-range inputs and 25% large exponents. The 2% mix replaces 1% of ordinary exponents with 2 and 1% with 0.5. Grouped and shuffled use the same pairs, with 50% ordinary powers, 25% squares and 25% square roots. The squares and square roots also load their exponents at runtime.

![pow runtime for Repository mix, Noninteger mix, Fresh ordinary, 2% squares or roots, Grouped control, Shuffled control, Squares only, Square roots](profiles/pow/mixes.png)

[Back to top](#ccmath-benchmarks)

#### pow individual workloads

The hard mix shuffles the inputs from all four hard workloads together.

![pow runtime for Ordinary, Wide range, Large exponents, Integer exponents, Hard mix, Bases near one, Subnormal outputs, Exact ties, Near midpoints](profiles/pow/diagnostics.png)

[Back to top](#ccmath-benchmarks)

### Detailed sin workloads

[Source timings (CSV)](profiles/sin/timings.csv)

Angles in radians range from tiny inputs to large arguments requiring range reduction. We also sample neighbors of multiples of pi and odd multiples of pi/2.

#### sin input mixes

The common mix gives equal weight to small angles, within pi/4, one turn and many turns. The 2% mix uses 98% small angles, 1% within pi/4 and 1% one turn. Grouped and shuffled use the same inputs, with 50% small angles, 25% within pi/4 and 25% one turn.

![sin runtime for Common mix, 2% alternate, Grouped control, Shuffled control](profiles/sin/mixes.png)

[Back to top](#ccmath-benchmarks)

#### sin individual workloads

The hard mix shuffles the inputs from all four hard workloads together.

![sin runtime for Small angles, Within pi/4, One turn, Many turns, Hard mix, Near k pi, Near odd pi/2, Huge angles, Tiny angles](profiles/sin/diagnostics.png)

[Back to top](#ccmath-benchmarks)

### Detailed sqrt workloads

[Source timings (CSV)](profiles/sqrt/timings.csv)

Positive inputs include integer squares, their immediate neighbors, and powers of two. The extremes cover subnormals and both ends of the normal range.

#### sqrt input mixes

The common mix gives equal weight to magnitude below 1, moderate values, exact squares and powers of two. The 2% mix uses 98% magnitude below 1, 1% moderate values and 1% exact squares. Grouped and shuffled use the same inputs, with 50% magnitude below 1, 25% moderate values and 25% exact squares.

![sqrt runtime for Common mix, 2% alternate, Grouped control, Shuffled control](profiles/sqrt/mixes.png)

[Back to top](#ccmath-benchmarks)

#### sqrt individual workloads

The hard mix shuffles the inputs from all four hard workloads together.

![sqrt runtime for Magnitude below 1, Moderate values, Exact squares, Powers of two, Hard mix, Near squares, Subnormal inputs, Smallest normals, Largest normals](profiles/sqrt/diagnostics.png)

[Back to top](#ccmath-benchmarks)

### Detailed tan workloads

[Source timings (CSV)](profiles/tan/timings.csv)

Angles in radians range from tiny inputs to large arguments requiring range reduction. We also sample neighbors of multiples of pi and odd multiples of pi/2.

#### tan input mixes

The common mix gives equal weight to small angles, within pi/4, one turn and many turns. The 2% mix uses 98% small angles, 1% within pi/4 and 1% one turn. Grouped and shuffled use the same inputs, with 50% small angles, 25% within pi/4 and 25% one turn.

![tan runtime for Common mix, 2% alternate, Grouped control, Shuffled control](profiles/tan/mixes.png)

[Back to top](#ccmath-benchmarks)

#### tan individual workloads

The hard mix shuffles the inputs from all four hard workloads together.

![tan runtime for Small angles, Within pi/4, One turn, Many turns, Hard mix, Near k pi, Near odd pi/2, Huge angles, Tiny angles](profiles/tan/diagnostics.png)

[Back to top](#ccmath-benchmarks)

### Detailed trunc workloads

[Source timings (CSV)](profiles/trunc/timings.csv)

Signed fractions, whole numbers, and half integers cover common rounding cases. The hard sets include adjacent values around integers and the loss of fractional bits at 2^52.

#### trunc input mixes

The common mix gives equal weight to positive fractions, negative fractions, whole numbers and half integers. The 2% mix uses 98% positive fractions, 1% negative fractions and 1% whole numbers. Grouped and shuffled use the same inputs, with 50% positive fractions, 25% negative fractions and 25% whole numbers.

![trunc runtime for Common mix, 2% alternate, Grouped control, Shuffled control](profiles/trunc/mixes.png)

[Back to top](#ccmath-benchmarks)

#### trunc individual workloads

The hard mix shuffles the inputs from all four hard workloads together.

![trunc runtime for Positive fractions, Negative fractions, Whole numbers, Half integers, Hard mix, Near integers, Inside (-1, 1), Around 2^52, Subnormal inputs](profiles/trunc/diagnostics.png)

[Back to top](#ccmath-benchmarks)

## Compile-time initialization by function

### Compile-time initialization for cbrt

![Compile-time initialization for cbrt, common and hard inputs by overload](constant-initialization/cbrt.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a27111-39d9-76db-ba1b-088a24d10ae0)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for copysign

![Compile-time initialization for copysign, common inputs by overload](constant-initialization/copysign.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a27111-b4c3-7032-b4a2-e829b70054d0)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for cos

![Compile-time initialization for cos, common and hard inputs by overload](constant-initialization/cos.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a27111-f450-74d3-aa03-dcb75f7f7e41)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for exp

![Compile-time initialization for exp, common and hard inputs by overload](constant-initialization/exp.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a27112-6ded-710c-9227-18804e4ce28a)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for exp2

![Compile-time initialization for exp2, common and hard inputs by overload](constant-initialization/exp2.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a27112-e7d5-74c2-a4d4-b03628ccc863)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for expm1

![Compile-time initialization for expm1, common and hard inputs by overload](constant-initialization/expm1.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a27113-6174-7584-bfe0-eb7cd2b78dd1)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for floor

![Compile-time initialization for floor, common inputs by overload](constant-initialization/floor.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a27113-db3e-717e-bb9e-a998154b7b2e)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for fmod

![Compile-time initialization for fmod, common inputs by overload](constant-initialization/fmod.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a27114-555a-7421-a374-dbbdceb2973e)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for hypot

![Compile-time initialization for hypot, common and hard inputs by overload](constant-initialization/hypot.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a27114-cf0a-73a3-9371-fb681be8e509)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for log

![Compile-time initialization for log, common and hard inputs by overload](constant-initialization/log.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a27115-4983-73a9-acd0-8589dea27757)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for log10

![Compile-time initialization for log10, common and hard inputs by overload](constant-initialization/log10.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a27115-c352-76ac-bb94-5889d80eebe8)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for log1p

![Compile-time initialization for log1p, common and hard inputs by overload](constant-initialization/log1p.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a27116-3d89-77d0-8aa4-32b246c8a3b2)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for log2

![Compile-time initialization for log2, common and hard inputs by overload](constant-initialization/log2.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a27116-b770-7768-84ca-bade7d76ac0a)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for logb

![Compile-time initialization for logb, common inputs by overload](constant-initialization/logb.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a27117-3149-72d9-8382-6a994ab1e091)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for pow

![Compile-time initialization for pow, common and hard inputs by overload](constant-initialization/pow.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a27117-7025-736e-b0f7-c9e5f01196b2)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for sin

![Compile-time initialization for sin, common and hard inputs by overload](constant-initialization/sin.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a27118-5fb0-76c9-8e67-508591be1e9c)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for sqrt

![Compile-time initialization for sqrt, common and hard inputs by overload](constant-initialization/sqrt.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a27118-d97d-73cd-a5da-abfe2033720c)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for tan

![Compile-time initialization for tan, common and hard inputs by overload](constant-initialization/tan.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a27119-53c9-7488-af00-5c24bf524a89)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for trunc

![Compile-time initialization for trunc, common inputs by overload](constant-initialization/trunc.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a27119-cd77-745a-a6a8-6671ea4a350b)

[Back to top](#ccmath-benchmarks)

## MPFR accuracy

### Powers and roots

![P99 and maximum ULP error for ccm::cbrt, ccm::hypot](accuracy/powers-and-roots-1.png)

![P99 and maximum ULP error for ccm::pow, ccm::sqrt](accuracy/powers-and-roots-2.png)

![P99 and maximum ULP error for ccm::sqrt](accuracy/powers-and-roots-3.png)

[Back to top](#ccmath-benchmarks)

### Floating-point manipulation

![P99 and maximum ULP error for ccm::copysign](accuracy/floating-point-manipulation-1.png)

[Back to top](#ccmath-benchmarks)

### Trigonometry

![P99 and maximum ULP error for ccm::cos, ccm::sin](accuracy/trigonometry-1.png)

![P99 and maximum ULP error for ccm::sin, ccm::tan](accuracy/trigonometry-2.png)

![P99 and maximum ULP error for ccm::tan](accuracy/trigonometry-3.png)

[Back to top](#ccmath-benchmarks)

### Exponentials and logarithms

![P99 and maximum ULP error for ccm::exp, ccm::exp2](accuracy/exponentials-and-logarithms-1.png)

![P99 and maximum ULP error for ccm::exp2, ccm::expm1](accuracy/exponentials-and-logarithms-2.png)

![P99 and maximum ULP error for ccm::expm1, ccm::log](accuracy/exponentials-and-logarithms-3.png)

![P99 and maximum ULP error for ccm::log10, ccm::log1p](accuracy/exponentials-and-logarithms-4.png)

![P99 and maximum ULP error for ccm::log1p, ccm::log2](accuracy/exponentials-and-logarithms-5.png)

![P99 and maximum ULP error for ccm::log2](accuracy/exponentials-and-logarithms-6.png)

[Back to top](#ccmath-benchmarks)

### Rounding

![P99 and maximum ULP error for ccm::floor, ccm::trunc](accuracy/rounding-1.png)

![P99 and maximum ULP error for ccm::trunc](accuracy/rounding-2.png)

[Back to top](#ccmath-benchmarks)

### Basic operations

![P99 and maximum ULP error for ccm::fmod](accuracy/basic-operations-1.png)

[Back to top](#ccmath-benchmarks)
