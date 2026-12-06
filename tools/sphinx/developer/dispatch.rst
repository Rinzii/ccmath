Square-root dispatch (internal)
===============================

In ``ccmath/math/power/sqrt.hpp``, the floating-point overload checks whether
the call is being evaluated at compile time. At runtime it delegates to
``sqrt_rt``. During constant evaluation it computes a generic reference and
uses the constexpr builtin only if the folding check permits it.

Evaluation check
----------------

The helper uses the compiler's constant-evaluation builtin when available
and returns false otherwise.

.. doxygenfunction:: ccm::_internal::support::is_constant_evaluated
   :project: CCMath-internal

Runtime dispatch
----------------

The runtime policy selects the builtin when it is available for the argument
type and calls the generic kernel otherwise. Applications should call the
:doc:`public square-root overloads <../powers-and-roots>` instead.

.. doxygenfunction:: ccm::_internal::rt::sqrt_rt
   :project: CCMath-internal
