# CCMath benchmarks

Bencher Intel v1 | LLVM Clang 18.1.3 | 631eb8eef658 | [GitHub Actions run](https://github.com/Rinzii/ccmath/actions/runs/48858433480)

CCMath generic is our worst-case baseline. It implements the full function in software, though individual operations can still use hardware instructions.

## Index

[Methodology](#methodology) | [Runtime](#runtime) | [Compile-time initialization](#compile-time-initialization) | [MPFR accuracy](#mpfr-accuracy)

| Function | Runtime | Compile-time initialization | MPFR accuracy |
| --- | --- | --- | --- |
| cbrt | [Common and hard](#runtime-for-cbrt) | [Common and hard](#compile-time-initialization-for-cbrt) | [Powers and roots](#powers-and-roots) |
| copysign | [Common](#runtime-for-copysign) | [Common](#compile-time-initialization-for-copysign) | [Floating-point manipulation](#floating-point-manipulation) |
| cos | [Common and hard](#runtime-for-cos) | [Common and hard](#compile-time-initialization-for-cos) | [Trigonometry](#trigonometry) |
| exp | [Common and hard](#runtime-for-exp) | [Common and hard](#compile-time-initialization-for-exp) | [Exponentials and logarithms](#exponentials-and-logarithms) |
| exp2 | [Common and hard](#runtime-for-exp2) | [Common and hard](#compile-time-initialization-for-exp2) | [Exponentials and logarithms](#exponentials-and-logarithms) |
| expm1 | [Common and hard](#runtime-for-expm1) | [Common and hard](#compile-time-initialization-for-expm1) | [Exponentials and logarithms](#exponentials-and-logarithms) |
| floor | [Common](#runtime-for-floor) | [Common](#compile-time-initialization-for-floor) | [Rounding](#rounding) |
| fmod | [Common](#runtime-for-fmod) | [Common](#compile-time-initialization-for-fmod) | [Basic operations](#basic-operations) |
| hypot | [Common and hard](#runtime-for-hypot) | [Common and hard](#compile-time-initialization-for-hypot) | [Powers and roots](#powers-and-roots) |
| log | [Common and hard](#runtime-for-log) | [Common and hard](#compile-time-initialization-for-log) | [Exponentials and logarithms](#exponentials-and-logarithms) |
| log10 | [Common and hard](#runtime-for-log10) | [Common and hard](#compile-time-initialization-for-log10) | [Exponentials and logarithms](#exponentials-and-logarithms) |
| log1p | [Common and hard](#runtime-for-log1p) | [Common and hard](#compile-time-initialization-for-log1p) | [Exponentials and logarithms](#exponentials-and-logarithms) |
| log2 | [Common and hard](#runtime-for-log2) | [Common and hard](#compile-time-initialization-for-log2) | [Exponentials and logarithms](#exponentials-and-logarithms) |
| logb | [Common](#runtime-for-logb) | [Common](#compile-time-initialization-for-logb) | - |
| pow | [Common and hard](#runtime-for-pow) | [Common and hard](#compile-time-initialization-for-pow) | [Powers and roots](#powers-and-roots) |
| sin | [Common and hard](#runtime-for-sin) | [Common and hard](#compile-time-initialization-for-sin) | [Trigonometry](#trigonometry) |
| sqrt | [Common and hard](#runtime-for-sqrt) | [Common and hard](#compile-time-initialization-for-sqrt) | [Powers and roots](#powers-and-roots) |
| tan | [Common and hard](#runtime-for-tan) | [Common and hard](#compile-time-initialization-for-tan) | [Trigonometry](#trigonometry) |
| trunc | [Common](#runtime-for-trunc) | [Common](#compile-time-initialization-for-trunc) | [Rounding](#rounding) |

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

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a266c5-0c6d-72e9-8a69-8943018d1729), [2](https://bencher.dev/console/projects/ccmath/reports/01a266e5-cd1e-753f-a9a1-014f4ea10844), [3](https://bencher.dev/console/projects/ccmath/reports/01a266cf-fd02-760f-8dc6-698eb08a8f3a), [4](https://bencher.dev/console/projects/ccmath/reports/01a266e7-6fac-75b2-b6e5-5f2fca370b79)

[Back to top](#ccmath-benchmarks)

### Runtime for copysign

![Runtime for copysign, common inputs by overload](runtime/copysign.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a266c5-0c6d-72e9-8a69-8943018d1729), [2](https://bencher.dev/console/projects/ccmath/reports/01a266ef-5c80-73b9-9d50-936be2a45191), [3](https://bencher.dev/console/projects/ccmath/reports/01a266cf-fd02-760f-8dc6-698eb08a8f3a), [4](https://bencher.dev/console/projects/ccmath/reports/01a266f0-88fc-72f6-81f6-71d6595595a9)

[Back to top](#ccmath-benchmarks)

### Runtime for cos

![Runtime for cos, common and hard inputs by overload](runtime/cos.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a266c5-0c6d-72e9-8a69-8943018d1729), [2](https://bencher.dev/console/projects/ccmath/reports/01a266ef-5c80-73b9-9d50-936be2a45191), [3](https://bencher.dev/console/projects/ccmath/reports/01a266e5-cd1e-753f-a9a1-014f4ea10844), [4](https://bencher.dev/console/projects/ccmath/reports/01a266f4-ca36-75f4-a413-fcaa856b8870), [5](https://bencher.dev/console/projects/ccmath/reports/01a266cf-fd02-760f-8dc6-698eb08a8f3a), [6](https://bencher.dev/console/projects/ccmath/reports/01a266f0-88fc-72f6-81f6-71d6595595a9), [7](https://bencher.dev/console/projects/ccmath/reports/01a266eb-d74d-7660-8dd8-0725377611b7)

[Back to top](#ccmath-benchmarks)

### Runtime for exp

![Runtime for exp, common and hard inputs by overload](runtime/exp.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a266c5-0c6d-72e9-8a69-8943018d1729), [2](https://bencher.dev/console/projects/ccmath/reports/01a266ef-5c80-73b9-9d50-936be2a45191), [3](https://bencher.dev/console/projects/ccmath/reports/01a266e5-cd1e-753f-a9a1-014f4ea10844), [4](https://bencher.dev/console/projects/ccmath/reports/01a266f4-ca36-75f4-a413-fcaa856b8870), [5](https://bencher.dev/console/projects/ccmath/reports/01a266cf-fd02-760f-8dc6-698eb08a8f3a), [6](https://bencher.dev/console/projects/ccmath/reports/01a266f0-88fc-72f6-81f6-71d6595595a9), [7](https://bencher.dev/console/projects/ccmath/reports/01a266eb-d74d-7660-8dd8-0725377611b7)

[Back to top](#ccmath-benchmarks)

### Runtime for exp2

![Runtime for exp2, common and hard inputs by overload](runtime/exp2.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a266c5-0c6d-72e9-8a69-8943018d1729), [2](https://bencher.dev/console/projects/ccmath/reports/01a266e5-cd1e-753f-a9a1-014f4ea10844), [3](https://bencher.dev/console/projects/ccmath/reports/01a266cf-fd02-760f-8dc6-698eb08a8f3a), [4](https://bencher.dev/console/projects/ccmath/reports/01a266eb-d74d-7660-8dd8-0725377611b7)

[Back to top](#ccmath-benchmarks)

### Runtime for expm1

![Runtime for expm1, common and hard inputs by overload](runtime/expm1.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a266c6-ae2e-70bd-b405-3e0854bada55), [2](https://bencher.dev/console/projects/ccmath/reports/01a266ef-5c80-73b9-9d50-936be2a45191), [3](https://bencher.dev/console/projects/ccmath/reports/01a266e5-cd1e-753f-a9a1-014f4ea10844), [4](https://bencher.dev/console/projects/ccmath/reports/01a266f4-ca36-75f4-a413-fcaa856b8870), [5](https://bencher.dev/console/projects/ccmath/reports/01a266cf-fd02-760f-8dc6-698eb08a8f3a), [6](https://bencher.dev/console/projects/ccmath/reports/01a266f0-88fc-72f6-81f6-71d6595595a9), [7](https://bencher.dev/console/projects/ccmath/reports/01a266eb-d74d-7660-8dd8-0725377611b7)

[Back to top](#ccmath-benchmarks)

### Runtime for floor

![Runtime for floor, common inputs by overload](runtime/floor.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a266c6-ae2e-70bd-b405-3e0854bada55), [2](https://bencher.dev/console/projects/ccmath/reports/01a266ef-5c80-73b9-9d50-936be2a45191), [3](https://bencher.dev/console/projects/ccmath/reports/01a266cf-fd02-760f-8dc6-698eb08a8f3a), [4](https://bencher.dev/console/projects/ccmath/reports/01a266f1-b520-7034-972c-2309a9ac77a5)

[Back to top](#ccmath-benchmarks)

### Runtime for fmod

![Runtime for fmod, common inputs by overload](runtime/fmod.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a266c6-ae2e-70bd-b405-3e0854bada55), [2](https://bencher.dev/console/projects/ccmath/reports/01a266ef-5c80-73b9-9d50-936be2a45191), [3](https://bencher.dev/console/projects/ccmath/reports/01a266cf-fd02-760f-8dc6-698eb08a8f3a), [4](https://bencher.dev/console/projects/ccmath/reports/01a266f1-b520-7034-972c-2309a9ac77a5)

[Back to top](#ccmath-benchmarks)

### Runtime for hypot

![Runtime for hypot, common and hard inputs by overload](runtime/hypot.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a266c6-ae2e-70bd-b405-3e0854bada55), [2](https://bencher.dev/console/projects/ccmath/reports/01a266ef-5c80-73b9-9d50-936be2a45191), [3](https://bencher.dev/console/projects/ccmath/reports/01a266e5-cd1e-753f-a9a1-014f4ea10844), [4](https://bencher.dev/console/projects/ccmath/reports/01a266f4-ca36-75f4-a413-fcaa856b8870), [5](https://bencher.dev/console/projects/ccmath/reports/01a266d1-9fe7-73e1-9209-1241d97b5b6f), [6](https://bencher.dev/console/projects/ccmath/reports/01a266f1-b520-7034-972c-2309a9ac77a5), [7](https://bencher.dev/console/projects/ccmath/reports/01a266eb-d74d-7660-8dd8-0725377611b7), [8](https://bencher.dev/console/projects/ccmath/reports/01a266f5-f611-7740-863f-6ad948f4f60b)

[Back to top](#ccmath-benchmarks)

### Runtime for log

![Runtime for log, common and hard inputs by overload](runtime/log.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a266c8-51a5-739f-a1bd-ee054133a3dd), [2](https://bencher.dev/console/projects/ccmath/reports/01a266ef-5c80-73b9-9d50-936be2a45191), [3](https://bencher.dev/console/projects/ccmath/reports/01a266e7-6fac-75b2-b6e5-5f2fca370b79), [4](https://bencher.dev/console/projects/ccmath/reports/01a266f4-ca36-75f4-a413-fcaa856b8870), [5](https://bencher.dev/console/projects/ccmath/reports/01a266d1-9fe7-73e1-9209-1241d97b5b6f), [6](https://bencher.dev/console/projects/ccmath/reports/01a266f1-b520-7034-972c-2309a9ac77a5), [7](https://bencher.dev/console/projects/ccmath/reports/01a266eb-d74d-7660-8dd8-0725377611b7), [8](https://bencher.dev/console/projects/ccmath/reports/01a266f5-f611-7740-863f-6ad948f4f60b)

[Back to top](#ccmath-benchmarks)

### Runtime for log10

![Runtime for log10, common and hard inputs by overload](runtime/log10.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a266c8-51a5-739f-a1bd-ee054133a3dd), [2](https://bencher.dev/console/projects/ccmath/reports/01a266ef-5c80-73b9-9d50-936be2a45191), [3](https://bencher.dev/console/projects/ccmath/reports/01a266e5-cd1e-753f-a9a1-014f4ea10844), [4](https://bencher.dev/console/projects/ccmath/reports/01a266f4-ca36-75f4-a413-fcaa856b8870), [5](https://bencher.dev/console/projects/ccmath/reports/01a266d1-9fe7-73e1-9209-1241d97b5b6f), [6](https://bencher.dev/console/projects/ccmath/reports/01a266f1-b520-7034-972c-2309a9ac77a5), [7](https://bencher.dev/console/projects/ccmath/reports/01a266eb-d74d-7660-8dd8-0725377611b7), [8](https://bencher.dev/console/projects/ccmath/reports/01a266f5-f611-7740-863f-6ad948f4f60b)

[Back to top](#ccmath-benchmarks)

### Runtime for log1p

![Runtime for log1p, common and hard inputs by overload](runtime/log1p.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a266c8-51a5-739f-a1bd-ee054133a3dd), [2](https://bencher.dev/console/projects/ccmath/reports/01a266ef-5c80-73b9-9d50-936be2a45191), [3](https://bencher.dev/console/projects/ccmath/reports/01a266e7-6fac-75b2-b6e5-5f2fca370b79), [4](https://bencher.dev/console/projects/ccmath/reports/01a266f4-ca36-75f4-a413-fcaa856b8870), [5](https://bencher.dev/console/projects/ccmath/reports/01a266d1-9fe7-73e1-9209-1241d97b5b6f), [6](https://bencher.dev/console/projects/ccmath/reports/01a266f1-b520-7034-972c-2309a9ac77a5), [7](https://bencher.dev/console/projects/ccmath/reports/01a266eb-d74d-7660-8dd8-0725377611b7), [8](https://bencher.dev/console/projects/ccmath/reports/01a266f5-f611-7740-863f-6ad948f4f60b)

[Back to top](#ccmath-benchmarks)

### Runtime for log2

![Runtime for log2, common and hard inputs by overload](runtime/log2.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a266c8-51a5-739f-a1bd-ee054133a3dd), [2](https://bencher.dev/console/projects/ccmath/reports/01a266ef-5c80-73b9-9d50-936be2a45191), [3](https://bencher.dev/console/projects/ccmath/reports/01a266e7-6fac-75b2-b6e5-5f2fca370b79), [4](https://bencher.dev/console/projects/ccmath/reports/01a266f4-ca36-75f4-a413-fcaa856b8870), [5](https://bencher.dev/console/projects/ccmath/reports/01a266d1-9fe7-73e1-9209-1241d97b5b6f), [6](https://bencher.dev/console/projects/ccmath/reports/01a266f1-b520-7034-972c-2309a9ac77a5), [7](https://bencher.dev/console/projects/ccmath/reports/01a266eb-d74d-7660-8dd8-0725377611b7), [8](https://bencher.dev/console/projects/ccmath/reports/01a266f5-f611-7740-863f-6ad948f4f60b)

[Back to top](#ccmath-benchmarks)

### Runtime for logb

![Runtime for logb, common inputs by overload](runtime/logb.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a266c8-51a5-739f-a1bd-ee054133a3dd), [2](https://bencher.dev/console/projects/ccmath/reports/01a266d1-9fe7-73e1-9209-1241d97b5b6f)

[Back to top](#ccmath-benchmarks)

### Runtime for pow

![Runtime for pow, common and hard inputs by overload](runtime/pow.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a266c9-f440-7398-bce4-52e90165905f), [2](https://bencher.dev/console/projects/ccmath/reports/01a266f0-88fc-72f6-81f6-71d6595595a9), [3](https://bencher.dev/console/projects/ccmath/reports/01a266e7-6fac-75b2-b6e5-5f2fca370b79), [4](https://bencher.dev/console/projects/ccmath/reports/01a266f4-ca36-75f4-a413-fcaa856b8870), [5](https://bencher.dev/console/projects/ccmath/reports/01a266d3-4206-7197-9807-0c64f58f87c6), [6](https://bencher.dev/console/projects/ccmath/reports/01a266f1-b520-7034-972c-2309a9ac77a5), [7](https://bencher.dev/console/projects/ccmath/reports/01a266eb-d74d-7660-8dd8-0725377611b7), [8](https://bencher.dev/console/projects/ccmath/reports/01a266f5-f611-7740-863f-6ad948f4f60b)

[Back to top](#ccmath-benchmarks)

### Runtime for sin

![Runtime for sin, common and hard inputs by overload](runtime/sin.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a266ce-5a25-76ce-995b-b164184ea03a), [2](https://bencher.dev/console/projects/ccmath/reports/01a266f0-88fc-72f6-81f6-71d6595595a9), [3](https://bencher.dev/console/projects/ccmath/reports/01a266e7-6fac-75b2-b6e5-5f2fca370b79), [4](https://bencher.dev/console/projects/ccmath/reports/01a266f4-ca36-75f4-a413-fcaa856b8870), [5](https://bencher.dev/console/projects/ccmath/reports/01a266d3-4206-7197-9807-0c64f58f87c6), [6](https://bencher.dev/console/projects/ccmath/reports/01a266f1-b520-7034-972c-2309a9ac77a5), [7](https://bencher.dev/console/projects/ccmath/reports/01a266eb-d74d-7660-8dd8-0725377611b7), [8](https://bencher.dev/console/projects/ccmath/reports/01a266f5-f611-7740-863f-6ad948f4f60b)

[Back to top](#ccmath-benchmarks)

### Runtime for sqrt

![Runtime for sqrt, common and hard inputs by overload](runtime/sqrt.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a266ce-5a25-76ce-995b-b164184ea03a), [2](https://bencher.dev/console/projects/ccmath/reports/01a266f0-88fc-72f6-81f6-71d6595595a9), [3](https://bencher.dev/console/projects/ccmath/reports/01a266e7-6fac-75b2-b6e5-5f2fca370b79), [4](https://bencher.dev/console/projects/ccmath/reports/01a266f4-ca36-75f4-a413-fcaa856b8870), [5](https://bencher.dev/console/projects/ccmath/reports/01a266d3-4206-7197-9807-0c64f58f87c6), [6](https://bencher.dev/console/projects/ccmath/reports/01a266f1-b520-7034-972c-2309a9ac77a5), [7](https://bencher.dev/console/projects/ccmath/reports/01a266eb-d74d-7660-8dd8-0725377611b7), [8](https://bencher.dev/console/projects/ccmath/reports/01a266f5-f611-7740-863f-6ad948f4f60b)

[Back to top](#ccmath-benchmarks)

### Runtime for tan

![Runtime for tan, common and hard inputs by overload](runtime/tan.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a266ce-5a25-76ce-995b-b164184ea03a), [2](https://bencher.dev/console/projects/ccmath/reports/01a266f0-88fc-72f6-81f6-71d6595595a9), [3](https://bencher.dev/console/projects/ccmath/reports/01a266e7-6fac-75b2-b6e5-5f2fca370b79), [4](https://bencher.dev/console/projects/ccmath/reports/01a266f4-ca36-75f4-a413-fcaa856b8870), [5](https://bencher.dev/console/projects/ccmath/reports/01a266d7-6d9d-72c9-bbde-be8cfc55a2c6), [6](https://bencher.dev/console/projects/ccmath/reports/01a266f2-e0f5-760c-b354-193fe2f4d68d), [7](https://bencher.dev/console/projects/ccmath/reports/01a266eb-d74d-7660-8dd8-0725377611b7), [8](https://bencher.dev/console/projects/ccmath/reports/01a266f5-f611-7740-863f-6ad948f4f60b), [9](https://bencher.dev/console/projects/ccmath/reports/01a266d3-4206-7197-9807-0c64f58f87c6)

[Back to top](#ccmath-benchmarks)

### Runtime for trunc

![Runtime for trunc, common inputs by overload](runtime/trunc.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a266ce-5a25-76ce-995b-b164184ea03a), [2](https://bencher.dev/console/projects/ccmath/reports/01a266f0-88fc-72f6-81f6-71d6595595a9), [3](https://bencher.dev/console/projects/ccmath/reports/01a266d7-6d9d-72c9-bbde-be8cfc55a2c6), [4](https://bencher.dev/console/projects/ccmath/reports/01a266f2-e0f5-760c-b354-193fe2f4d68d)

[Back to top](#ccmath-benchmarks)

## Compile-time initialization by function

### Compile-time initialization for cbrt

![Compile-time initialization for cbrt, common and hard inputs by overload](constant-initialization/cbrt.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a2669f-6a21-76c5-b9a1-3081efd7bf54)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for copysign

![Compile-time initialization for copysign, common inputs by overload](constant-initialization/copysign.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a266b7-dd2c-7326-bcb0-f6af8442c43f)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for cos

![Compile-time initialization for cos, common and hard inputs by overload](constant-initialization/cos.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a266bc-7e79-7660-8088-ec141f1cc048)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for exp

![Compile-time initialization for exp, common and hard inputs by overload](constant-initialization/exp.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a266bc-f846-76a0-ab9b-a4c8bd9ca293)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for exp2

![Compile-time initialization for exp2, common and hard inputs by overload](constant-initialization/exp2.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a266bd-71e6-7059-971b-f061f220d137)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for expm1

![Compile-time initialization for expm1, common and hard inputs by overload](constant-initialization/expm1.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a266bd-eb58-73aa-9f07-5e8a6797e1d5)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for floor

![Compile-time initialization for floor, common inputs by overload](constant-initialization/floor.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a266be-6566-75f8-9c96-4dff5cc328fd)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for fmod

![Compile-time initialization for fmod, common inputs by overload](constant-initialization/fmod.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a266be-e05a-7008-b5c3-b1be75b559d5)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for hypot

![Compile-time initialization for hypot, common and hard inputs by overload](constant-initialization/hypot.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a266bf-5a4a-7282-85ae-3f6ad21d5ea7)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for log

![Compile-time initialization for log, common and hard inputs by overload](constant-initialization/log.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a266bf-d4c6-71f9-9d65-87f4553216c2)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for log10

![Compile-time initialization for log10, common and hard inputs by overload](constant-initialization/log10.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a266c0-4f51-73e9-baf1-ae5f06478118)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for log1p

![Compile-time initialization for log1p, common and hard inputs by overload](constant-initialization/log1p.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a266c0-c99e-729d-97f5-903ba36eebf3)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for log2

![Compile-time initialization for log2, common and hard inputs by overload](constant-initialization/log2.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a266c1-436c-7081-a6db-69b5b01471a8)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for logb

![Compile-time initialization for logb, common inputs by overload](constant-initialization/logb.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a266c1-bcf5-7531-a280-ce59d6274761)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for pow

![Compile-time initialization for pow, common and hard inputs by overload](constant-initialization/pow.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a266c1-fb33-7396-8fc4-f08734173ab0)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for sin

![Compile-time initialization for sin, common and hard inputs by overload](constant-initialization/sin.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a266c3-2507-7319-9845-eeb1072a4033)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for sqrt

![Compile-time initialization for sqrt, common and hard inputs by overload](constant-initialization/sqrt.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a266c3-9eb1-7193-9378-a3383c4e21dd)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for tan

![Compile-time initialization for tan, common and hard inputs by overload](constant-initialization/tan.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a266c4-189a-7292-9e0e-f289e4a08c52)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for trunc

![Compile-time initialization for trunc, common inputs by overload](constant-initialization/trunc.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a266c4-92d3-7444-a910-0e0555ab2945)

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
