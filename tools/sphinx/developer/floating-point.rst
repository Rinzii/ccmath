Sign bits and floating-point layouts
====================================

Consider ``ccm::copysign(3.0, -0.0)``. Comparing the second argument with
zero loses the distinction between positive and negative zero. The generic
implementation reads the sign bit directly.

Copying a sign
--------------

.. doxygenfunction:: ccm::_internal::gen::copysign_gen
   :project: CCMath-internal

In ``ccmath/math/fmanip/__copysign/kernel.hpp``, ``copysign_gen`` starts
with the representation of ``mag``. It calls ``sign()`` on the representation
of ``sgn`` and passes that sign to ``set_sign()``. If the signs differ,
``set_sign()`` toggles just the sign bit. The exponent and significand of
``mag`` stay intact.

.. doxygenstruct:: ccm::_internal::types::Sign
   :project: CCMath-internal
   :members: POS, NEG, is_pos, is_neg
   :undoc-members:

A negative NaN also supplies a negative sign. The test below calls the
generic implementation directly because the public overload can use a
compiler builtin even during constant evaluation.

.. code-block:: cpp

   #include <ccmath/math/fmanip/copysign.hpp>
   #include <limits>

   constexpr auto nan_value = std::numeric_limits<double>::quiet_NaN();
   constexpr auto negative_nan = ccm::copysign(nan_value, -1.0);

   static_assert(ccm::_internal::gen::copysign_gen(3.0, negative_nan) == -3.0);
   static_assert(ccm::copysign(3.0, -0.0) == -3.0);

See ``CopysignNaNSign`` in ``tests/src/math/fmanip/copysign_test.cpp``
for the case where the magnitude is zero. It uses ``std::signbit`` to
check the sign of the returned zero.

Choosing a layout
-----------------

.. doxygenstruct:: ccm::_internal::support::fp::FPBits
   :project: CCMath-internal
   :members: storage_type, get_val
   :undoc-members:

In ``ccmath/__internal/support/fp/fp_bits.hpp``, constructing ``FPBits<T>``
from a ``T`` copies its representation into ``storage_type``. Constructing
it from a ``storage_type`` treats the argument as the bits themselves.
``get_val()`` converts the stored bits back to ``T`` with ``bit_cast``.

For example, setting just the low bit of a binary64 value gives the
smallest positive subnormal. The type of the constructor argument
determines which value we get.

.. code-block:: cpp

   #include <ccmath/__internal/support/fp/fp_bits.hpp>
   #include <limits>

   using Bits = ccm::_internal::support::fp::FPBits<double>;
   constexpr Bits::storage_type low_bit = 1;

   static_assert(Bits{1.0}.get_val() == 1.0);
   static_assert(Bits{low_bit}.get_val() == std::numeric_limits<double>::denorm_min());

Use the layout selected by ``get_fp_type<T>()`` when working with
``long double``. The selector uses ``LDBL_MANT_DIG`` to distinguish
binary64, the 80-bit extended format, and binary128. Using
``sizeof(long double)`` alone can be misleading because it includes padding.
