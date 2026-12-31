Argument types and overloads
============================

The call ``ccm::nextafter(1.0F, 2)`` takes one step from
``1.0`` toward ``2.0`` in ``double``. Taking the step in ``float`` first
would give a different value after conversion to ``double``.

Selecting a common type
-----------------------

The aliases in ``ccmath/__internal/support/cmath_result.hpp`` separate
overload selection from the choice of precision.

.. doxygentypedef:: ccm::_internal::support::enable_if_mixed_arithmetic_t
   :project: CCMath-internal

Use this constraint on the overload that accepts a mix of arithmetic types.
It removes that overload from consideration if any argument is non-arithmetic.

.. doxygentypedef:: ccm::_internal::support::cmath_result_t
   :project: CCMath-internal

For arguments passed by value, each integral type contributes ``double``.
The alias removes cv-qualifiers from the other types and takes the common
type of the resulting list. If all the arguments are ``float`` the result
stays ``float``. A single ``long double`` argument makes the common type
``long double``.

Forwarding to the floating-point overload
-----------------------------------------

In ``ccmath/math/basic/fma.hpp`` the mixed overload converts each argument
to ``shared_type`` before calling ``ccm::fma<shared_type>``. The overload
with one floating-point type calls ``_internal::support::fp::dispatch_fma``. Keeping
that overload constrained to floating-point types also lets a call with
three integers reach the conversion step.

For comparisons the common type applies to the operands. For example,
``ccm::isless(1, 2)`` in ``ccmath/math/compare/isless.hpp`` converts both
integers to ``double`` before comparing them. The return type is ``bool``.

Checking the type and value
---------------------------

.. code-block:: cpp

   #include <ccmath/math/basic/fma.hpp>
   #include <ccmath/math/fmanip/nextafter.hpp>
   #include <limits>
   #include <type_traits>

   static_assert(std::is_same_v<decltype(ccm::fma(1.0F, 2, 3.0F)), double>);
   static_assert(std::is_same_v<decltype(ccm::fma(1.0F, 2, 3.0L)), long double>);

   constexpr auto step = ccm::nextafter(1.0F, 2);
   static_assert(step == 1.0 + std::numeric_limits<double>::epsilon());

The corresponding regression tests are in ``tests/src/math/basic/fma_test.cpp``
and ``tests/src/math/fmanip/nextafter_test.cpp``. When changing a binary
overload, also try swapping the argument types to catch a conversion that
depends on the first argument alone.
