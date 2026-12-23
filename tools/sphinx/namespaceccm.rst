Math functions
==============

Include ``<ccmath/ccmath.hpp>`` for the math functions in ``ccm`` or use the
individual headers listed by family.

.. toctree::
   :maxdepth: 1

   basic-operations
   classification-and-comparison
   exponentials-and-logarithms
   floating-point-manipulation
   rounding
   powers-and-roots
   trigonometry
   hyperbolic
   gamma-and-interpolation

.. _ccm-common-type:

Common floating-point type
--------------------------

For functions such as ``pow``, ``hypot``, and ``fma``, the types of the
operands determine the precision of the calculation. An integer counts
as a ``double`` when choosing the common type.

.. list-table::
   :header-rows: 1

   * - Operands
     - Common type
   * - At least one ``long double``
     - ``long double``
   * - All ``float``
     - ``float``
   * - Any other combination of standard arithmetic types
     - ``double``

For example, ``ccm::pow(2.0f, 3)`` returns a ``double`` and
``ccm::pow(2.0f, 3.0f)`` returns a ``float``. The comparison functions
return ``bool`` even when they convert their operands before comparing.

An argument with a fixed type has its own role. For example, the integer
exponent in ``ccm::ldexp(1.5f, 2)`` leaves the result type as ``float``.
