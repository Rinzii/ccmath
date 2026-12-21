# Extension headers

To use a function in ccm::ext, include its header directly.
For example, [ccmath/ext/radians.hpp](radians.hpp) provides ccm::ext::radians for converting degrees to radians.

These APIs may change between major releases.

For [align_up and align_down](align.hpp), the alignment must be a power of two and the alignment minus one must fit in the result type.
If the next multiple is too large, align_up returns zero. For a nonnegative size, reject a result smaller than the input.

[ceil_div](ceil_div.hpp) returns zero for a zero divisor.
Dividing the minimum signed value by −1 returns the maximum value of the type if the quotient is unrepresentable.

[batch.hpp](batch.hpp) provides elementwise operations in `ccm::ext::batch`.
Use contiguous arrays of the same floating-point type. The output may replace either input or be disjoint from both. The quotient array in `remquo` must be separate. No vector alignment or padding is required.
