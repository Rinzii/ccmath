Polynomial evaluation and rounding
==================================

Pass the coefficients to ``support::polyeval`` in order of increasing
degree. For example, to evaluate :math:`3 + 4x + 5x^2` at ``x = 2``,
pass the constant term ``3.0`` immediately after ``x``.

.. code-block:: cpp

   #include <ccmath/__internal/support/poly_eval.hpp>

   static_assert(ccm::_internal::support::polyeval(2.0, 3.0, 4.0, 5.0) == 31.0);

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
   :start-at: const double c0 = pow_madd(x,
   :end-at: return pow_quadratic(x2, c0, c1, c2)
   :dedent:

The quadratic is ``c0 + dx2 * (c1 + dx2 * c2)``. During constant evaluation
with rounding to nearest, ``pow_quadratic`` evaluates this expression
directly. Otherwise it calls ``support::polyeval``. Regrouping the same
real polynomial can change which intermediate values round.

Choosing a multiply-add
-----------------------

The general templates in ``__internal/support/multiply_add.hpp`` evaluate
``(x * y) + z``. When ``CCMATH_TARGET_CPU_HAS_FMA`` is defined, overloads
for ``float`` and ``double`` use ``multiply_add_builtin``. A kernel that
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

   #include <ccmath/__internal/types/double_double.hpp>

   constexpr auto sum = ccm::_internal::types::two_sum(1.0, 0x1p-54);
   static_assert(sum.hi == 1.0);
   static_assert(sum.lo == 0x1p-54);

For examples involving cancellation and halfway products, see
``tests/src/math/internal/types/double_double_test.cpp``.
