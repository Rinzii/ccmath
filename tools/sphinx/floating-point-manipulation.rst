Floating-point manipulation
===========================

.. cpp:namespace:: ccm

.. doxygengroup:: fmanip
   :desc-only:

.. ccmath-index:: fmanip

   scalbn  Scales a value by an integer power of the floating-point radix.

.. list-table:: Stepping to an adjacent floating-point value
   :header-rows: 1

   * - Call
     - Direction
     - Result type
   * - :ref:`nextafter(1.0f, 2.0L) <ccm-nextafter>`
     - Toward the target after converting both arguments to their common type
     - ``long double``
   * - :ref:`nexttoward(1.0f, 2.0L) <ccm-nexttoward>`
     - Toward the ``long double`` target in the starting value's precision
     - ``float``
   * - :ref:`nextup(1.0f) <ccm-nextup>`
     - Toward positive infinity
     - ``float``
   * - :ref:`nextdown(1.0f) <ccm-nextdown>`
     - Toward negative infinity
     - ``float``
