# CCMath benchmarks

Bencher Intel v1 | LLVM Clang 18.1.3 (runtime) | GCC 13.3.0 (initialization) | f9bb0b7b33fb | [GitHub Actions run](https://github.com/Rinzii/ccmath/actions/runs/49209327086/attempts/1)

We use CCMath's generic implementation as the baseline for each function. It can still use instructions such as FMA, though it doesn't call the corresponding compiler builtin.

## Index

[Methodology](#methodology) | [Runtime](#runtime) | [Input mixes](#input-mixes) | [Detailed workloads](#detailed-workloads) | [Compile-time initialization](#compile-time-initialization) | [MPFR accuracy](#mpfr-accuracy)

| Function | Runtime                               | Input mixes                                  | Individual workloads                                   | Compile-time initialization                               | MPFR accuracy                                               |
|----------|---------------------------------------|----------------------------------------------|--------------------------------------------------------|-----------------------------------------------------------|-------------------------------------------------------------|
| cbrt     | [Common and hard](#runtime-for-cbrt)  | [Input mixes](#cbrt-input-mixes)             | [Individual workloads](#cbrt-individual-workloads)     | [Common and hard](#compile-time-initialization-for-cbrt)  | [Powers and roots](#powers-and-roots)                       |
| copysign | [Common](#runtime-for-copysign)       | [Input mixes](#copysign-input-mixes)         | [Individual workloads](#copysign-individual-workloads) | [Common](#compile-time-initialization-for-copysign)       | [Floating-point manipulation](#floating-point-manipulation) |
| cos      | [Common and hard](#runtime-for-cos)   | [Input mixes](#cos-input-mixes)              | [Individual workloads](#cos-individual-workloads)      | [Common and hard](#compile-time-initialization-for-cos)   | [Trigonometry](#trigonometry)                               |
| exp      | [Common and hard](#runtime-for-exp)   | [Input mixes](#exp-input-mixes)              | [Individual workloads](#exp-individual-workloads)      | [Common and hard](#compile-time-initialization-for-exp)   | [Exponentials and logarithms](#exponentials-and-logarithms) |
| exp2     | [Common and hard](#runtime-for-exp2)  | [Input mixes](#exp2-input-mixes)             | [Individual workloads](#exp2-individual-workloads)     | [Common and hard](#compile-time-initialization-for-exp2)  | [Exponentials and logarithms](#exponentials-and-logarithms) |
| expm1    | [Common and hard](#runtime-for-expm1) | [Input mixes](#expm1-input-mixes)            | [Individual workloads](#expm1-individual-workloads)    | [Common and hard](#compile-time-initialization-for-expm1) | [Exponentials and logarithms](#exponentials-and-logarithms) |
| floor    | [Common](#runtime-for-floor)          | [Input mixes](#floor-input-mixes)            | [Individual workloads](#floor-individual-workloads)    | [Common](#compile-time-initialization-for-floor)          | [Rounding](#rounding)                                       |
| fmod     | [Common](#runtime-for-fmod)           | [Input mixes](#fmod-input-mixes)             | [Individual workloads](#fmod-individual-workloads)     | [Common](#compile-time-initialization-for-fmod)           | [Basic operations](#basic-operations)                       |
| hypot    | [Common and hard](#runtime-for-hypot) | [Input mixes](#hypot-input-mixes)            | [Individual workloads](#hypot-individual-workloads)    | [Common and hard](#compile-time-initialization-for-hypot) | [Powers and roots](#powers-and-roots)                       |
| log      | [Common and hard](#runtime-for-log)   | [Input mixes](#log-input-mixes)              | [Individual workloads](#log-individual-workloads)      | [Common and hard](#compile-time-initialization-for-log)   | [Exponentials and logarithms](#exponentials-and-logarithms) |
| log10    | [Common and hard](#runtime-for-log10) | [Input mixes](#log10-input-mixes)            | [Individual workloads](#log10-individual-workloads)    | [Common and hard](#compile-time-initialization-for-log10) | [Exponentials and logarithms](#exponentials-and-logarithms) |
| log1p    | [Common and hard](#runtime-for-log1p) | [Input mixes](#log1p-input-mixes)            | [Individual workloads](#log1p-individual-workloads)    | [Common and hard](#compile-time-initialization-for-log1p) | [Exponentials and logarithms](#exponentials-and-logarithms) |
| log2     | [Common and hard](#runtime-for-log2)  | [Input mixes](#log2-input-mixes)             | [Individual workloads](#log2-individual-workloads)     | [Common and hard](#compile-time-initialization-for-log2)  | [Exponentials and logarithms](#exponentials-and-logarithms) |
| logb     | [Common](#runtime-for-logb)           | [Input mixes](#logb-input-mixes)             | [Individual workloads](#logb-individual-workloads)     | [Common](#compile-time-initialization-for-logb)           | -                                                           |
| pow      | [Common and hard](#runtime-for-pow)   | [Mixes, squares and roots](#pow-input-mixes) | [Individual workloads](#pow-individual-workloads)      | [Common and hard](#compile-time-initialization-for-pow)   | [Powers and roots](#powers-and-roots)                       |
| sin      | [Common and hard](#runtime-for-sin)   | [Input mixes](#sin-input-mixes)              | [Individual workloads](#sin-individual-workloads)      | [Common and hard](#compile-time-initialization-for-sin)   | [Trigonometry](#trigonometry)                               |
| sqrt     | [Common and hard](#runtime-for-sqrt)  | [Input mixes](#sqrt-input-mixes)             | [Individual workloads](#sqrt-individual-workloads)     | [Common and hard](#compile-time-initialization-for-sqrt)  | [Powers and roots](#powers-and-roots)                       |
| tan      | [Common and hard](#runtime-for-tan)   | [Input mixes](#tan-input-mixes)              | [Individual workloads](#tan-individual-workloads)      | [Common and hard](#compile-time-initialization-for-tan)   | [Trigonometry](#trigonometry)                               |
| trunc    | [Common](#runtime-for-trunc)          | [Input mixes](#trunc-input-mixes)            | [Individual workloads](#trunc-individual-workloads)    | [Common](#compile-time-initialization-for-trunc)          | [Rounding](#rounding)                                       |

## Methodology

**Inputs**

For each overload, we give every library the same inputs.
We sample the common inputs uniformly. For the hard inputs, we include cases such as large angles for sin and subnormal values for sqrt.

<details><summary>Input seeds</summary>

To reproduce a set of inputs, look up the seed for that overload and workload in corpus.json.
You can also see [how we generate the inputs](https://github.com/Rinzii/ccmath/blob/f9bb0b7b33fb82cff86fb2d66750bb769d8b0fd6/benchmarks/src/standard/prepare_corpus.py).

</details>

**Runtime**

We load the inputs before timing each function. After warmup, we time the functions in random order.
The bars show mean wall time and the whiskers extend one sample standard deviation on either side of the mean.
We calculate each ratio using the generic CCMath result from the same batch. We time GCEM in a separate batch.
The overview shows nanoseconds per batch while the individual charts show nanoseconds per call.

**Paired workloads**

GitHub runner | Native Linux x64 | clang 18.1.3 | Intel(R) Xeon(R) 6975P-C

We use the same inputs and warmups for each library and give each call order equal weight.
We report the median time per call and estimate confidence intervals from paired bootstrap samples. Percentages compare CCMath's median time with each library's median. We use gray when the change rounds to zero or its confidence interval includes zero.

### Input mixes

- For functions other than pow, the **Common mix** gives each common workload equal weight. The [alternate mix](https://github.com/Rinzii/ccmath/blob/f9bb0b7b33fb82cff86fb2d66750bb769d8b0fd6/benchmarks/campaign/paired_profiles.py) favors the first workload in the chart. The grouped and shuffled controls use the same inputs in different orders.
- For [pow](https://github.com/Rinzii/ccmath/blob/f9bb0b7b33fb82cff86fb2d66750bb769d8b0fd6/benchmarks/campaign/pow_inputs.py), we load the exponents at runtime. The **Repository mix** combines the inputs from our standard pow benchmarks. The **Noninteger mix** includes ordinary inputs, a wider range of bases and large exponents. We also vary how often we square the base or take its square root.
- For the hard mix, we combine the hard inputs and shuffle them.

**Constant initialization**

We include a library in a [compile-time comparison](https://github.com/Rinzii/ccmath/blob/f9bb0b7b33fb82cff86fb2d66750bb769d8b0fd6/benchmarks/campaign/compile_bench.py) only if every input in that case compiles as a constant expression.
We use the same compiler flags for all builds, including the control that omits the math calls.
We space the common inputs evenly. For hard inputs, we use fixed patterns or seed Python's Random with the overload and index.
After warmup, we reverse the build order each round.

**Accuracy**

We round to nearest with ties to even. We increase MPFR's precision until both bounds round to the same value in the result type.
For finite results, we report the 99th percentile and maximum error in ULP. We count disagreements on nonfinite results separately.

## Runtime

![Runtime means](runtime-means.png)

## Compile-time initialization

![Compile-time initialization means](constant-initialization-means.png)

## Runtime by function

### Runtime for cbrt

![Runtime for cbrt, common and hard inputs by overload](runtime/cbrt.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a272c4-96aa-76a1-a93c-070d0428be9c) | [2](https://bencher.dev/console/projects/ccmath/reports/01a272d7-c636-743f-98d2-da0073518e68) | [3](https://bencher.dev/console/projects/ccmath/reports/01a272cc-af18-754d-bdea-9e2f78046c03) | [4](https://bencher.dev/console/projects/ccmath/reports/01a272d9-6407-7034-b660-b7cce8a3c034)

[Back to top](#ccmath-benchmarks)

### Runtime for copysign

![Runtime for copysign, common inputs by overload](runtime/copysign.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a272c4-96aa-76a1-a93c-070d0428be9c) | [2](https://bencher.dev/console/projects/ccmath/reports/01a272de-76b6-750b-8ace-ede1a15de004) | [3](https://bencher.dev/console/projects/ccmath/reports/01a272cc-af18-754d-bdea-9e2f78046c03) | [4](https://bencher.dev/console/projects/ccmath/reports/01a272df-9e5a-72d2-826a-0076878ca016)

[Back to top](#ccmath-benchmarks)

### Runtime for cos

![Runtime for cos, common and hard inputs by overload](runtime/cos.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a272c4-96aa-76a1-a93c-070d0428be9c) | [2](https://bencher.dev/console/projects/ccmath/reports/01a272de-76b6-750b-8ace-ede1a15de004) | [3](https://bencher.dev/console/projects/ccmath/reports/01a272d7-c636-743f-98d2-da0073518e68) | [4](https://bencher.dev/console/projects/ccmath/reports/01a272e3-505d-7238-be0e-22646dcf99b9) | [5](https://bencher.dev/console/projects/ccmath/reports/01a272cc-af18-754d-bdea-9e2f78046c03) | [6](https://bencher.dev/console/projects/ccmath/reports/01a272df-9e5a-72d2-826a-0076878ca016) | [7](https://bencher.dev/console/projects/ccmath/reports/01a272db-00e5-7053-a04b-e540eaa0bfe4)

[Back to top](#ccmath-benchmarks)

### Runtime for exp

![Runtime for exp, common and hard inputs by overload](runtime/exp.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a272c4-96aa-76a1-a93c-070d0428be9c) | [2](https://bencher.dev/console/projects/ccmath/reports/01a272de-76b6-750b-8ace-ede1a15de004) | [3](https://bencher.dev/console/projects/ccmath/reports/01a272d7-c636-743f-98d2-da0073518e68) | [4](https://bencher.dev/console/projects/ccmath/reports/01a272e3-505d-7238-be0e-22646dcf99b9) | [5](https://bencher.dev/console/projects/ccmath/reports/01a272cc-af18-754d-bdea-9e2f78046c03) | [6](https://bencher.dev/console/projects/ccmath/reports/01a272df-9e5a-72d2-826a-0076878ca016) | [7](https://bencher.dev/console/projects/ccmath/reports/01a272db-00e5-7053-a04b-e540eaa0bfe4)

[Back to top](#ccmath-benchmarks)

### Runtime for exp2

![Runtime for exp2, common and hard inputs by overload](runtime/exp2.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a272c4-96aa-76a1-a93c-070d0428be9c) | [2](https://bencher.dev/console/projects/ccmath/reports/01a272d7-c636-743f-98d2-da0073518e68) | [3](https://bencher.dev/console/projects/ccmath/reports/01a272cc-af18-754d-bdea-9e2f78046c03) | [4](https://bencher.dev/console/projects/ccmath/reports/01a272db-00e5-7053-a04b-e540eaa0bfe4)

[Back to top](#ccmath-benchmarks)

### Runtime for expm1

![Runtime for expm1, common and hard inputs by overload](runtime/expm1.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a272c6-338d-730f-891b-114215ddafc2) | [2](https://bencher.dev/console/projects/ccmath/reports/01a272de-76b6-750b-8ace-ede1a15de004) | [3](https://bencher.dev/console/projects/ccmath/reports/01a272d7-c636-743f-98d2-da0073518e68) | [4](https://bencher.dev/console/projects/ccmath/reports/01a272e3-505d-7238-be0e-22646dcf99b9) | [5](https://bencher.dev/console/projects/ccmath/reports/01a272cc-af18-754d-bdea-9e2f78046c03) | [6](https://bencher.dev/console/projects/ccmath/reports/01a272df-9e5a-72d2-826a-0076878ca016) | [7](https://bencher.dev/console/projects/ccmath/reports/01a272db-00e5-7053-a04b-e540eaa0bfe4)

[Back to top](#ccmath-benchmarks)

### Runtime for floor

![Runtime for floor, common inputs by overload](runtime/floor.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a272c6-338d-730f-891b-114215ddafc2) | [2](https://bencher.dev/console/projects/ccmath/reports/01a272de-76b6-750b-8ace-ede1a15de004) | [3](https://bencher.dev/console/projects/ccmath/reports/01a272cc-af18-754d-bdea-9e2f78046c03) | [4](https://bencher.dev/console/projects/ccmath/reports/01a272df-9e5a-72d2-826a-0076878ca016)

[Back to top](#ccmath-benchmarks)

### Runtime for fmod

![Runtime for fmod, common inputs by overload](runtime/fmod.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a272c6-338d-730f-891b-114215ddafc2) | [2](https://bencher.dev/console/projects/ccmath/reports/01a272de-76b6-750b-8ace-ede1a15de004) | [3](https://bencher.dev/console/projects/ccmath/reports/01a272cc-af18-754d-bdea-9e2f78046c03) | [4](https://bencher.dev/console/projects/ccmath/reports/01a272df-9e5a-72d2-826a-0076878ca016)

[Back to top](#ccmath-benchmarks)

### Runtime for hypot

![Runtime for hypot, common and hard inputs by overload](runtime/hypot.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a272c6-338d-730f-891b-114215ddafc2) | [2](https://bencher.dev/console/projects/ccmath/reports/01a272de-76b6-750b-8ace-ede1a15de004) | [3](https://bencher.dev/console/projects/ccmath/reports/01a272d7-c636-743f-98d2-da0073518e68) | [4](https://bencher.dev/console/projects/ccmath/reports/01a272e3-505d-7238-be0e-22646dcf99b9) | [5](https://bencher.dev/console/projects/ccmath/reports/01a272ce-52e2-70c3-aa58-5eb088e0060b) | [6](https://bencher.dev/console/projects/ccmath/reports/01a272df-9e5a-72d2-826a-0076878ca016) | [7](https://bencher.dev/console/projects/ccmath/reports/01a272db-00e5-7053-a04b-e540eaa0bfe4)

[Back to top](#ccmath-benchmarks)

### Runtime for log

![Runtime for log, common and hard inputs by overload](runtime/log.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a272c7-d0d4-7533-9c84-1756b58057f2) | [2](https://bencher.dev/console/projects/ccmath/reports/01a272de-76b6-750b-8ace-ede1a15de004) | [3](https://bencher.dev/console/projects/ccmath/reports/01a272d9-6407-7034-b660-b7cce8a3c034) | [4](https://bencher.dev/console/projects/ccmath/reports/01a272e3-505d-7238-be0e-22646dcf99b9) | [5](https://bencher.dev/console/projects/ccmath/reports/01a272ce-52e2-70c3-aa58-5eb088e0060b) | [6](https://bencher.dev/console/projects/ccmath/reports/01a272e0-c5ee-7366-b50f-d5c45c209e7b) | [7](https://bencher.dev/console/projects/ccmath/reports/01a272db-00e5-7053-a04b-e540eaa0bfe4)

[Back to top](#ccmath-benchmarks)

### Runtime for log10

![Runtime for log10, common and hard inputs by overload](runtime/log10.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a272c7-d0d4-7533-9c84-1756b58057f2) | [2](https://bencher.dev/console/projects/ccmath/reports/01a272de-76b6-750b-8ace-ede1a15de004) | [3](https://bencher.dev/console/projects/ccmath/reports/01a272d7-c636-743f-98d2-da0073518e68) | [4](https://bencher.dev/console/projects/ccmath/reports/01a272e3-505d-7238-be0e-22646dcf99b9) | [5](https://bencher.dev/console/projects/ccmath/reports/01a272ce-52e2-70c3-aa58-5eb088e0060b) | [6](https://bencher.dev/console/projects/ccmath/reports/01a272e0-c5ee-7366-b50f-d5c45c209e7b) | [7](https://bencher.dev/console/projects/ccmath/reports/01a272db-00e5-7053-a04b-e540eaa0bfe4)

[Back to top](#ccmath-benchmarks)

### Runtime for log1p

![Runtime for log1p, common and hard inputs by overload](runtime/log1p.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a272c7-d0d4-7533-9c84-1756b58057f2) | [2](https://bencher.dev/console/projects/ccmath/reports/01a272de-76b6-750b-8ace-ede1a15de004) | [3](https://bencher.dev/console/projects/ccmath/reports/01a272d9-6407-7034-b660-b7cce8a3c034) | [4](https://bencher.dev/console/projects/ccmath/reports/01a272e3-505d-7238-be0e-22646dcf99b9) | [5](https://bencher.dev/console/projects/ccmath/reports/01a272ce-52e2-70c3-aa58-5eb088e0060b) | [6](https://bencher.dev/console/projects/ccmath/reports/01a272e0-c5ee-7366-b50f-d5c45c209e7b) | [7](https://bencher.dev/console/projects/ccmath/reports/01a272db-00e5-7053-a04b-e540eaa0bfe4)

[Back to top](#ccmath-benchmarks)

### Runtime for log2

![Runtime for log2, common and hard inputs by overload](runtime/log2.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a272c7-d0d4-7533-9c84-1756b58057f2) | [2](https://bencher.dev/console/projects/ccmath/reports/01a272de-76b6-750b-8ace-ede1a15de004) | [3](https://bencher.dev/console/projects/ccmath/reports/01a272d9-6407-7034-b660-b7cce8a3c034) | [4](https://bencher.dev/console/projects/ccmath/reports/01a272e3-505d-7238-be0e-22646dcf99b9) | [5](https://bencher.dev/console/projects/ccmath/reports/01a272ce-52e2-70c3-aa58-5eb088e0060b) | [6](https://bencher.dev/console/projects/ccmath/reports/01a272e0-c5ee-7366-b50f-d5c45c209e7b) | [7](https://bencher.dev/console/projects/ccmath/reports/01a272db-00e5-7053-a04b-e540eaa0bfe4)

[Back to top](#ccmath-benchmarks)

### Runtime for logb

![Runtime for logb, common inputs by overload](runtime/logb.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a272c7-d0d4-7533-9c84-1756b58057f2) | [2](https://bencher.dev/console/projects/ccmath/reports/01a272ce-52e2-70c3-aa58-5eb088e0060b)

[Back to top](#ccmath-benchmarks)

### Runtime for pow

![Runtime for pow, common and hard inputs by overload](runtime/pow.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a272c9-72f2-7373-bebc-56f6732bba1c) | [2](https://bencher.dev/console/projects/ccmath/reports/01a272de-76b6-750b-8ace-ede1a15de004) | [3](https://bencher.dev/console/projects/ccmath/reports/01a272d9-6407-7034-b660-b7cce8a3c034) | [4](https://bencher.dev/console/projects/ccmath/reports/01a272e3-505d-7238-be0e-22646dcf99b9) | [5](https://bencher.dev/console/projects/ccmath/reports/01a272cf-ef90-715b-a705-81a3a36c6863) | [6](https://bencher.dev/console/projects/ccmath/reports/01a272e0-c5ee-7366-b50f-d5c45c209e7b) | [7](https://bencher.dev/console/projects/ccmath/reports/01a272db-00e5-7053-a04b-e540eaa0bfe4) | [8](https://bencher.dev/console/projects/ccmath/reports/01a272e4-77b5-7187-9081-687ea28f3346)

[Back to top](#ccmath-benchmarks)

### Runtime for sin

![Runtime for sin, common and hard inputs by overload](runtime/sin.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a272cb-111f-7601-882c-5476a787cb42) | [2](https://bencher.dev/console/projects/ccmath/reports/01a272df-9e5a-72d2-826a-0076878ca016) | [3](https://bencher.dev/console/projects/ccmath/reports/01a272d9-6407-7034-b660-b7cce8a3c034) | [4](https://bencher.dev/console/projects/ccmath/reports/01a272e3-505d-7238-be0e-22646dcf99b9) | [5](https://bencher.dev/console/projects/ccmath/reports/01a272cf-ef90-715b-a705-81a3a36c6863) | [6](https://bencher.dev/console/projects/ccmath/reports/01a272e0-c5ee-7366-b50f-d5c45c209e7b) | [7](https://bencher.dev/console/projects/ccmath/reports/01a272db-00e5-7053-a04b-e540eaa0bfe4) | [8](https://bencher.dev/console/projects/ccmath/reports/01a272e4-77b5-7187-9081-687ea28f3346)

[Back to top](#ccmath-benchmarks)

### Runtime for sqrt

![Runtime for sqrt, common and hard inputs by overload](runtime/sqrt.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a272cb-111f-7601-882c-5476a787cb42) | [2](https://bencher.dev/console/projects/ccmath/reports/01a272df-9e5a-72d2-826a-0076878ca016) | [3](https://bencher.dev/console/projects/ccmath/reports/01a272d9-6407-7034-b660-b7cce8a3c034) | [4](https://bencher.dev/console/projects/ccmath/reports/01a272e3-505d-7238-be0e-22646dcf99b9) | [5](https://bencher.dev/console/projects/ccmath/reports/01a272cf-ef90-715b-a705-81a3a36c6863) | [6](https://bencher.dev/console/projects/ccmath/reports/01a272e0-c5ee-7366-b50f-d5c45c209e7b) | [7](https://bencher.dev/console/projects/ccmath/reports/01a272db-00e5-7053-a04b-e540eaa0bfe4) | [8](https://bencher.dev/console/projects/ccmath/reports/01a272e4-77b5-7187-9081-687ea28f3346)

[Back to top](#ccmath-benchmarks)

### Runtime for tan

![Runtime for tan, common and hard inputs by overload](runtime/tan.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a272cb-111f-7601-882c-5476a787cb42) | [2](https://bencher.dev/console/projects/ccmath/reports/01a272df-9e5a-72d2-826a-0076878ca016) | [3](https://bencher.dev/console/projects/ccmath/reports/01a272d9-6407-7034-b660-b7cce8a3c034) | [4](https://bencher.dev/console/projects/ccmath/reports/01a272e3-505d-7238-be0e-22646dcf99b9) | [5](https://bencher.dev/console/projects/ccmath/reports/01a272cf-ef90-715b-a705-81a3a36c6863) | [6](https://bencher.dev/console/projects/ccmath/reports/01a272e0-c5ee-7366-b50f-d5c45c209e7b) | [7](https://bencher.dev/console/projects/ccmath/reports/01a272db-00e5-7053-a04b-e540eaa0bfe4) | [8](https://bencher.dev/console/projects/ccmath/reports/01a272e4-77b5-7187-9081-687ea28f3346)

[Back to top](#ccmath-benchmarks)

### Runtime for trunc

![Runtime for trunc, common inputs by overload](runtime/trunc.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a272cb-111f-7601-882c-5476a787cb42) | [2](https://bencher.dev/console/projects/ccmath/reports/01a272df-9e5a-72d2-826a-0076878ca016) | [3](https://bencher.dev/console/projects/ccmath/reports/01a272d1-8c5c-73ef-9215-8342a88193c4) | [4](https://bencher.dev/console/projects/ccmath/reports/01a272e0-c5ee-7366-b50f-d5c45c209e7b)

[Back to top](#ccmath-benchmarks)

## Detailed workloads

### Detailed cbrt workloads

[Source timings (CSV)](profiles/cbrt/timings.csv) | [Input mixes](#input-mixes)

We test exact integer cubes and their neighbors for both signs.

#### cbrt input mixes

![cbrt runtime for Common mix, 2% alternate, Grouped control, Shuffled control](profiles/cbrt/mixes.png)

[Back to top](#ccmath-benchmarks)

#### cbrt individual workloads

![cbrt runtime for Magnitude below 1, Moderate values, Exact cubes, Powers of two, Hard mix, Near cubes, Subnormal inputs, Smallest normals, Largest normals](profiles/cbrt/diagnostics.png)

[Back to top](#ccmath-benchmarks)

### Detailed copysign workloads

[Source timings (CSV)](profiles/copysign/timings.csv) | [Input mixes](#input-mixes)

We also test positive and negative zero in either argument.

#### copysign input mixes

![copysign runtime for Common mix, 2% alternate, Grouped control, Shuffled control](profiles/copysign/mixes.png)

[Back to top](#ccmath-benchmarks)

#### copysign individual workloads

![copysign runtime for Positive sign, Negative sign, Matching signs, Opposite signs, Hard mix, Signed zero donor, Zero magnitude, Subnormal values, Largest normals](profiles/copysign/diagnostics.png)

[Back to top](#ccmath-benchmarks)

### Detailed cos workloads

[Source timings (CSV)](profiles/cos/timings.csv) | [Input mixes](#input-mixes)

We also test angles near multiples of pi and odd multiples of pi/2.

#### cos input mixes

![cos runtime for Common mix, 2% alternate, Grouped control, Shuffled control](profiles/cos/mixes.png)

[Back to top](#ccmath-benchmarks)

#### cos individual workloads

![cos runtime for Small angles, Within pi/4, One turn, Many turns, Hard mix, Near k pi, Near odd pi/2, Huge angles, Tiny angles](profiles/cos/diagnostics.png)

[Back to top](#ccmath-benchmarks)

### Detailed exp workloads

[Source timings (CSV)](profiles/exp/timings.csv) | [Input mixes](#input-mixes)

We include half steps in the binary exponent, subnormal results and values near overflow.

#### exp input mixes

![exp runtime for Common mix, 2% alternate, Grouped control, Shuffled control](profiles/exp/mixes.png)

[Back to top](#ccmath-benchmarks)

#### exp individual workloads

![exp runtime for Inside (-1, 1), Decay, Growth, Multiples of ln 2, Hard mix, Near zero, Half-step neighbors, Near overflow, Subnormal results](profiles/exp/diagnostics.png)

[Back to top](#ccmath-benchmarks)

### Detailed exp2 workloads

[Source timings (CSV)](profiles/exp2/timings.csv) | [Input mixes](#input-mixes)

We include half steps in the binary exponent, subnormal results and values near overflow.

#### exp2 input mixes

![exp2 runtime for Common mix, 2% alternate, Grouped control, Shuffled control](profiles/exp2/mixes.png)

[Back to top](#ccmath-benchmarks)

#### exp2 individual workloads

![exp2 runtime for Inside (-1, 1), Decay, Growth, Integer exponents, Hard mix, Near zero, Half-step neighbors, Near overflow, Subnormal results](profiles/exp2/diagnostics.png)

[Back to top](#ccmath-benchmarks)

### Detailed expm1 workloads

[Source timings (CSV)](profiles/expm1/timings.csv) | [Input mixes](#input-mixes)

We test near zero and around the point where the result rounds to -1.

#### expm1 input mixes

![expm1 runtime for Common mix, 2% alternate, Grouped control, Shuffled control](profiles/expm1/mixes.png)

[Back to top](#ccmath-benchmarks)

#### expm1 individual workloads

![expm1 runtime for Inside (-1, 1), Decay, Growth, Multiples of ln 2, Hard mix, Near zero, Half-step neighbors, Near overflow, Rounding to -1](profiles/expm1/diagnostics.png)

[Back to top](#ccmath-benchmarks)

### Detailed floor workloads

[Source timings (CSV)](profiles/floor/timings.csv) | [Input mixes](#input-mixes)

We test around integers and at 2^52, where doubles can no longer represent fractions.

#### floor input mixes

![floor runtime for Common mix, 2% alternate, Grouped control, Shuffled control](profiles/floor/mixes.png)

[Back to top](#ccmath-benchmarks)

#### floor individual workloads

![floor runtime for Positive fractions, Negative fractions, Whole numbers, Half integers, Hard mix, Near integers, Inside (-1, 1), Around 2^52, Subnormal inputs](profiles/floor/diagnostics.png)

[Back to top](#ccmath-benchmarks)

### Detailed fmod workloads

[Source timings (CSV)](profiles/fmod/timings.csv) | [Input mixes](#input-mixes)

We use exact integer multiples and their neighbors to test where the quotient changes.

#### fmod input mixes

![fmod runtime for Common mix, 2% alternate, Grouped control, Shuffled control](profiles/fmod/mixes.png)

[Back to top](#ccmath-benchmarks)

#### fmod individual workloads

![fmod runtime for Smaller dividend, Unit period, Exact multiples, Mixed signs, Hard mix, Near multiples, Near equal size, Wide exponent gap, Subnormal operands](profiles/fmod/diagnostics.png)

[Back to top](#ccmath-benchmarks)

### Detailed hypot workloads

[Source timings (CSV)](profiles/hypot/timings.csv) | [Input mixes](#input-mixes)

We include scaled 3-4-5 triangles and cases where squaring either input overflows or underflows.

#### hypot input mixes

![hypot runtime for Common mix, 2% alternate, Grouped control, Shuffled control](profiles/hypot/mixes.png)

[Back to top](#ccmath-benchmarks)

#### hypot individual workloads

![hypot runtime for Signed vectors, Equal magnitudes, 3-4-5 triangles, On an axis, Hard mix, Wide exponent gap, Near equal size, Subnormal operands, Large operands](profiles/hypot/diagnostics.png)

[Back to top](#ccmath-benchmarks)

### Detailed log workloads

[Source timings (CSV)](profiles/log/timings.csv) | [Input mixes](#input-mixes)

We sample the full binary64 exponent range and also test values near one and powers of two.

#### log input mixes

![log runtime for Common mix, 2% alternate, Grouped control, Shuffled control](profiles/log/mixes.png)

[Back to top](#ccmath-benchmarks)

#### log individual workloads

![log runtime for Fractions, Moderate values, Powers of two, Wide exponents, Hard mix, Magnitude near 1, Near powers of two, Subnormal inputs, Largest normals](profiles/log/diagnostics.png)

[Back to top](#ccmath-benchmarks)

### Detailed log10 workloads

[Source timings (CSV)](profiles/log10/timings.csv) | [Input mixes](#input-mixes)

We sample the full binary64 exponent range and also test values near one and powers of ten.

#### log10 input mixes

![log10 runtime for Common mix, 2% alternate, Grouped control, Shuffled control](profiles/log10/mixes.png)

[Back to top](#ccmath-benchmarks)

#### log10 individual workloads

![log10 runtime for Fractions, Moderate values, Powers of ten, Wide exponents, Hard mix, Magnitude near 1, Near powers of ten, Subnormal inputs, Largest normals](profiles/log10/diagnostics.png)

[Back to top](#ccmath-benchmarks)

### Detailed log1p workloads

[Source timings (CSV)](profiles/log1p/timings.csv) | [Input mixes](#input-mixes)

We include values near -1 and cases where adding 1 loses either term to rounding.

#### log1p input mixes

![log1p runtime for Common mix, 2% alternate, Grouped control, Shuffled control](profiles/log1p/mixes.png)

[Back to top](#ccmath-benchmarks)

#### log1p individual workloads

![log1p runtime for Negative changes, Positive changes, Small changes, 1+x powers of two, Hard mix, Just above -1, Rounding 1+x to 1, Subnormal changes, Loss of the +1](profiles/log1p/diagnostics.png)

[Back to top](#ccmath-benchmarks)

### Detailed log2 workloads

[Source timings (CSV)](profiles/log2/timings.csv) | [Input mixes](#input-mixes)

We sample the full binary64 exponent range and also test values near one and powers of two.

#### log2 input mixes

![log2 runtime for Common mix, 2% alternate, Grouped control, Shuffled control](profiles/log2/mixes.png)

[Back to top](#ccmath-benchmarks)

#### log2 individual workloads

![log2 runtime for Fractions, Moderate values, Powers of two, Wide exponents, Hard mix, Magnitude near 1, Near powers of two, Subnormal inputs, Largest normals](profiles/log2/diagnostics.png)

[Back to top](#ccmath-benchmarks)

### Detailed logb workloads

[Source timings (CSV)](profiles/logb/timings.csv) | [Input mixes](#input-mixes)

We test both signs around powers of two, where the exponent changes.

#### logb input mixes

![logb runtime for Common mix, 2% alternate, Grouped control, Shuffled control](profiles/logb/mixes.png)

[Back to top](#ccmath-benchmarks)

#### logb individual workloads

![logb runtime for Fractions, Moderate values, Powers of two, Wide exponents, Hard mix, Magnitude near 1, Near powers of two, Subnormal inputs, Largest normals](profiles/logb/diagnostics.png)

[Back to top](#ccmath-benchmarks)

### Detailed pow workloads

[Source timings (CSV)](profiles/pow/timings.csv) | [Input mixes](#input-mixes)

#### pow input mixes

![pow runtime for Repository mix, Noninteger mix, Fresh ordinary, 2% squares or roots, Grouped control, Shuffled control, Squares only, Square roots](profiles/pow/mixes.png)

[Back to top](#ccmath-benchmarks)

#### pow individual workloads

![pow runtime for Ordinary, Wide range, Large exponents, Integer exponents, Hard mix, Bases near one, Subnormal outputs, Exact ties, Near midpoints](profiles/pow/diagnostics.png)

[Back to top](#ccmath-benchmarks)

### Detailed sin workloads

[Source timings (CSV)](profiles/sin/timings.csv) | [Input mixes](#input-mixes)

We also test angles near multiples of pi and odd multiples of pi/2.

#### sin input mixes

![sin runtime for Common mix, 2% alternate, Grouped control, Shuffled control](profiles/sin/mixes.png)

[Back to top](#ccmath-benchmarks)

#### sin individual workloads

![sin runtime for Small angles, Within pi/4, One turn, Many turns, Hard mix, Near k pi, Near odd pi/2, Huge angles, Tiny angles](profiles/sin/diagnostics.png)

[Back to top](#ccmath-benchmarks)

### Detailed sqrt workloads

[Source timings (CSV)](profiles/sqrt/timings.csv) | [Input mixes](#input-mixes)

We test exact integer squares and the values immediately above or below them.

#### sqrt input mixes

![sqrt runtime for Common mix, 2% alternate, Grouped control, Shuffled control](profiles/sqrt/mixes.png)

[Back to top](#ccmath-benchmarks)

#### sqrt individual workloads

![sqrt runtime for Magnitude below 1, Moderate values, Exact squares, Powers of two, Hard mix, Near squares, Subnormal inputs, Smallest normals, Largest normals](profiles/sqrt/diagnostics.png)

[Back to top](#ccmath-benchmarks)

### Detailed tan workloads

[Source timings (CSV)](profiles/tan/timings.csv) | [Input mixes](#input-mixes)

We also test angles near multiples of pi and odd multiples of pi/2.

#### tan input mixes

![tan runtime for Common mix, 2% alternate, Grouped control, Shuffled control](profiles/tan/mixes.png)

[Back to top](#ccmath-benchmarks)

#### tan individual workloads

![tan runtime for Small angles, Within pi/4, One turn, Many turns, Hard mix, Near k pi, Near odd pi/2, Huge angles, Tiny angles](profiles/tan/diagnostics.png)

[Back to top](#ccmath-benchmarks)

### Detailed trunc workloads

[Source timings (CSV)](profiles/trunc/timings.csv) | [Input mixes](#input-mixes)

We test around integers and at 2^52, where doubles can no longer represent fractions.

#### trunc input mixes

![trunc runtime for Common mix, 2% alternate, Grouped control, Shuffled control](profiles/trunc/mixes.png)

[Back to top](#ccmath-benchmarks)

#### trunc individual workloads

![trunc runtime for Positive fractions, Negative fractions, Whole numbers, Half integers, Hard mix, Near integers, Inside (-1, 1), Around 2^52, Subnormal inputs](profiles/trunc/diagnostics.png)

[Back to top](#ccmath-benchmarks)

## Compile-time initialization by function

### Compile-time initialization for cbrt

![Compile-time initialization for cbrt, common and hard inputs by overload](constant-initialization/cbrt.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a272bc-5caf-72c9-8776-4f3d1d108af5)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for copysign

![Compile-time initialization for copysign, common inputs by overload](constant-initialization/copysign.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a272bc-d396-710c-a4eb-dcea74d77fe2)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for cos

![Compile-time initialization for cos, common and hard inputs by overload](constant-initialization/cos.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a272bd-0fbf-735d-8c4c-38bf29322d84)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for exp

![Compile-time initialization for exp, common and hard inputs by overload](constant-initialization/exp.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a272bd-86a9-7542-996d-3c0c602d1cc5)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for exp2

![Compile-time initialization for exp2, common and hard inputs by overload](constant-initialization/exp2.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a272bd-fd75-732b-9e68-fcf38faabf38)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for expm1

![Compile-time initialization for expm1, common and hard inputs by overload](constant-initialization/expm1.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a272be-840f-7588-a6e5-563bc3e744b6)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for floor

![Compile-time initialization for floor, common inputs by overload](constant-initialization/floor.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a272be-fafd-76a3-b3d6-f876cbd61e5b)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for fmod

![Compile-time initialization for fmod, common inputs by overload](constant-initialization/fmod.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a272bf-71d4-7078-9ec0-27e5fc93d319)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for hypot

![Compile-time initialization for hypot, common and hard inputs by overload](constant-initialization/hypot.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a272bf-adf8-779f-ac3c-95616bd33473)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for log

![Compile-time initialization for log, common and hard inputs by overload](constant-initialization/log.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a272c0-250c-71db-a1a2-3f08cb729778)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for log10

![Compile-time initialization for log10, common and hard inputs by overload](constant-initialization/log10.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a272c0-9c03-778d-b7c4-2c0cd7e985dc)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for log1p

![Compile-time initialization for log1p, common and hard inputs by overload](constant-initialization/log1p.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a272c1-18a6-778d-8863-372764273b80)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for log2

![Compile-time initialization for log2, common and hard inputs by overload](constant-initialization/log2.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a272c1-9027-7583-a95a-87ab520a3cf3)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for logb

![Compile-time initialization for logb, common inputs by overload](constant-initialization/logb.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a272c2-078d-77bc-9ac1-944abf24779a)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for pow

![Compile-time initialization for pow, common and hard inputs by overload](constant-initialization/pow.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a272c2-43aa-7017-9c1b-2e777691fa72)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for sin

![Compile-time initialization for sin, common and hard inputs by overload](constant-initialization/sin.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a272c2-f5a1-75f5-bf1e-da1d3d5d2d1e)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for sqrt

![Compile-time initialization for sqrt, common and hard inputs by overload](constant-initialization/sqrt.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a272c3-6c8a-757d-ae88-499af282e0c9)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for tan

![Compile-time initialization for tan, common and hard inputs by overload](constant-initialization/tan.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a272c3-e35c-74d9-9263-92e70523aaf8)

[Back to top](#ccmath-benchmarks)

### Compile-time initialization for trunc

![Compile-time initialization for trunc, common inputs by overload](constant-initialization/trunc.png)

Bencher batches [1](https://bencher.dev/console/projects/ccmath/reports/01a272c4-5a59-7066-8b1c-bc366685e648)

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
