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

The constant path uses the bits of the significand and exponent in
``constexpr`` square root. It rounds the root using the remainder and the
configured direction. The kernel preserves the sign of a zero argument.

Runtime dispatch
----------------

.. doxygenfunction:: ccm::_internal::rt::sqrt_rt
   :project: CCMath-internal

``rt::sqrt_rt`` handles domain errors. It calls ``sqrt_unchecked``, which
selects a native square root instruction if the target and floating-point
format support one. Otherwise it uses ``gen::sqrt_gen``. Both paths
use CCMath's handling of the floating-point environment. Intrinsics
for single values live in ``__internal/math/accel/scalar/``.

The separate packed kernels in ``__internal/math/accel/simd/`` respect
``CCM_CONFIG_DISABLE_RUNTIME_SIMD``. This switch leaves scalar square
root, rounding and fused multiply-add instructions available. With
``CCM_CONFIG_ENABLE_RUNTIME_CPU_DETECTION`` the x86 kernels share one
immutable feature record, initialized on first use. Without that switch
the compiler target determines instruction support.

The tests in
``tests/src/math/power/sqrt_test.cpp`` exercise the
:doc:`public overload <../functions/sqrt>`. The independent compilation
test in ``tests/independence/check.py`` checks for unexpected external
mathematical symbols in the generated code.
