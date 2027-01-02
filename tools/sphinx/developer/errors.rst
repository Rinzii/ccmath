Error reporting and rounding modes
==================================

In ``ccmath/math/expo/log.hpp`` the public overload handles zero and
negative arguments separately from the kernel for positive finite inputs.
This keeps the return value and the requests to report the error together.

.. list-table::
   :header-rows: 1

   * - Call
     - Return value
     - Requested errno
     - Requested exception
   * - ``ccm::log(-0.0)``
     - Negative infinity
     - ``ERANGE``
     - ``CCM_FE_DIVBYZERO``
   * - ``ccm::log(-1.0)``
     - Quiet NaN
     - ``EDOM``
     - ``CCM_FE_INVALID``

Both signs of zero take the same branch. A check for ``num <= 0`` that
treated every such argument as a domain error would also change the
result of ``log(0.0)``.

Runtime reporting
-----------------

.. doxygenfunction:: ccm::_internal::support::fenv::ccm_math_err_handling
   :project: CCMath-internal

The mask in ``__internal/support/fenv/fenv_support.hpp`` controls errno
writes and floating-point exceptions independently. For example, a host
without a floating-point environment can still support errno. A compiler
that defines ``__NO_MATH_ERRNO__`` disables the errno bit. Defining
``__FAST_MATH__`` clears both bits.

.. doxygenfunction:: ccm::_internal::support::fenv::set_errno_if_required
   :project: CCMath-internal

Use the helper at the point where the function detects the error.
With ``CCMATH_DISABLE_ERRNO=ON`` in CMake, the helper leaves the caller's
errno unchanged at runtime.

.. doxygenfunction:: ccm::_internal::support::fenv::raise_except_if_required
   :project: CCMath-internal

Pass the ``CCM_FE_*`` constants from ``host_fenv.hpp``. When signaling is
enabled the helper calls ``host::raise_except``. Setting
``CCMATH_DISABLE_FENV=ON`` disables explicit signaling through this helper.
Arithmetic on the host can still set exception flags.

Constant evaluation
-------------------

During constant evaluation the exception helper returns without accessing
the host environment. When CCMath detects constant evaluation and allows
permissive errno handling, the errno helper also skips the write.

Setting ``CCMATH_DISABLE_PERMISSIVE_ERRNO_CONSTANTS=ON`` makes a nonzero
errno request call a non-constexpr function. An expression that reaches
that call can no longer initialize a ``constexpr`` variable. This applies
even when runtime errno writes are disabled.

Rounding modes
--------------

.. doxygenfunction:: ccm::_internal::support::fenv::get_rounding_mode
   :project: CCMath-internal

Use ``get_rounding_mode()`` from ``__internal/support/fenv/rounding_mode.hpp``
when a kernel needs the caller's rounding mode. At runtime it queries the
host or returns ``CCM_FE_TONEAREST`` when host access is disabled.

.. doxygenfunction:: ccm::_internal::support::fenv::constant_eval_rounding_mode
   :project: CCMath-internal

During constant evaluation the query uses ``CCM_CONSTEXPR_ROUNDING_MODE``,
which defaults to ``CCM_FE_TONEAREST``. This setting controls the decisions
CCMath makes in its own rounding code. It does not change how the compiler
evaluates an arithmetic expression.

Testing a reporting change
--------------------------

In ``tests/src/math/constexpr_errno_test.cpp`` the runtime test saves
errno, sets it to ``EDOM``, then calls ``log`` with a volatile zero.
A change to ``ERANGE`` shows that the write took place. Saving the observed
value before restoring errno lets the test check either configuration.
To check exception flags separately, see ``tests/conformance/fenv_exception_test.cpp``.
