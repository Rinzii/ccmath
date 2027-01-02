Polynomial evaluation and rounding
==================================

The kernel ``support::polyeval`` takes coefficients in order of increasing
degree. To evaluate :math:`3 + 4x + 5x^2` at ``x = 2``, the following
public calls show the same nesting with exactly representable inputs.

.. code-block:: cpp

   #include <ccmath/math/basic/fma.hpp>

   constexpr double x = 2.0;
   static_assert(ccm::fma(x, ccm::fma(x, 5.0, 4.0), 3.0) == 31.0);

The overloads in ``ccmath/__internal/support/poly_eval.hpp`` evaluate the
quadratic directly and recurse in groups of three steps for higher degrees.
Each step multiplies by ``x`` and adds the next coefficient. In this example the
inner call computes ``2 * 5 + 4`` and the outer call computes ``2 * 14 + 3``.

Reading a polynomial in pow
---------------------------

In ``ccmath/math/power/__pow/pow_impl.hpp``, the logarithm approximation
combines pairs of coefficients before evaluating a quadratic. Each pair
contributes a constant term and a term proportional to ``dx``. The call
uses ``dx2 = dx * dx`` so that consecutive pairs start two powers apart.

.. literalinclude:: ../../../include/ccmath/math/power/__pow/pow_impl.hpp
   :language: cpp
   :start-at: const double c0 = pow_madd<Bounded>(x,
   :end-at: return pow_quadratic(x2, c0, c1, c2)
   :dedent:

The quadratic is ``c0 + dx2 * (c1 + dx2 * c2)``. The bounded runtime
path evaluates it directly. The general path calls ``pow_quadratic``,
which uses direct arithmetic during constant evaluation with rounding
to nearest and ``support::polyeval`` otherwise. Regrouping a real
polynomial can change which intermediate values round.

Choosing a multiply-add
-----------------------

The general templates in ``__internal/support/multiply_add.hpp`` evaluate
``(x * y) + z``. When ``CCMATH_USE_FUSED_MULTIPLY_ADD`` is defined, overloads
for ``float`` and ``double`` use ``fused_multiply_add``. A kernel that
depends on a single rounding cannot assume every call to ``multiply_add``
has that property. The :doc:`public fma overloads <../functions/fma>`
use a separate dispatcher.

Keeping a small remainder
-------------------------

.. doxygentypedef:: ccm::_internal::types::DoubleDouble
   :project: CCMath-internal

``DoubleDouble`` stores a high part and a low part. In the logarithm
calculation above, ``pow`` carries the low part of the logarithm into
the multiplication by the exponent. Rounding the pair to one ``double``
before that multiplication can discard the contribution of the low part.

.. doxygenfunction:: ccm::_internal::types::two_sum
   :project: CCMath-internal

For example, under round-to-nearest with binary64, adding ``0x1p-54`` to
``1.0`` gives ``1.0``. The helper in ``__internal/types/double_double.hpp``
keeps the part lost to rounding in ``lo``.

.. code-block:: cpp

   #include <limits>

   constexpr double tiny = std::numeric_limits<double>::epsilon() / 4;
   constexpr double high = 1.0 + tiny;
   constexpr double low = tiny - (high - 1.0);
   static_assert(high == 1.0);
   static_assert(low == tiny);

Here the larger addend comes first. Subtracting it from the rounded sum
leaves the part of the small addend that survived rounding. The general
helper handles either order.

For examples involving cancellation and halfway products, see
``tests/src/math/internal/types/double_double_test.cpp``.
