Square-root dispatch
====================

Start with ``ccm::sqrt(9)`` in ``ccmath/math/power/sqrt.hpp``. The integer
overload converts ``9`` to ``double`` and calls ``ccm::sqrt<double>``.
From here the choice of implementation depends on where the call occurs.

Evaluation check
----------------

.. doxygenfunction:: ccm::_internal::support::is_constant_evaluated
   :project: CCMath-internal

The helper in ``__internal/support/is_constant_evaluated.hpp`` uses the
compiler's constant-evaluation builtin when available and returns false
otherwise. The floating-point overload uses an ordinary ``if`` here.
The same instantiation has to handle both a constant expression and a
runtime call.

.. code-block:: cpp

   #include <ccmath/math/power/sqrt.hpp>

   static_assert(ccm::sqrt(9) == 3.0);

   double square_root(double x)
   {
       return ccm::sqrt(x);
   }

Constant evaluation
-------------------

.. doxygenfunction:: ccm::_internal::gen::sqrt_gen
   :project: CCMath-internal

The floating-point overload first computes a reference value with
``sqrt_gen`` in ``power/__sqrt/kernel.hpp``. For ``double`` the kernel
returns either signed zero unchanged. It also handles infinities and NaNs
before computing the square root of a positive finite value.

.. doxygenfunction:: ccm::_internal::builtin::can_fold
   :project: CCMath-internal

If ``has_constexpr_sqrt<T>`` is true, ``can_fold`` checks the input and
reference for finiteness. It also requires the reference magnitude to lie
between twice the smallest positive normal value and half the largest
finite value, inclusive. Only then does ``sqrt`` return ``sqrt_ct(num)``.
For ``sqrt(-0.0)`` the magnitude check fails so the caller gets the original
negative zero from the generic kernel.

Runtime dispatch
----------------

.. doxygenfunction:: ccm::_internal::rt::sqrt_rt
   :project: CCMath-internal

At runtime the public overload goes straight to ``rt::sqrt_rt`` in
``power/__sqrt/policy.hpp``. Its ``if constexpr`` checks
``builtin::has_runtime_sqrt<T>``. If true, ``builtin::sqrt_rt`` in
``power/__sqrt/builtin.hpp`` selects the builtin for the argument type.
Otherwise the policy uses ``gen::sqrt_gen``.

For a regression that appears only at runtime, check which branch the
policy selects on the failing target. A test of the
:doc:`public overload <../powers-and-roots>` can exercise the builtin
without reaching the generic kernel. See ``tests/src/math/power/sqrt_test.cpp``
for constant expressions and signed zeros.
