Rounding functions
==================

.. cpp:namespace:: ccm

.. doxygengroup:: nearest
   :desc-only:

.. list-table:: Rounding 2.5 in round-to-nearest mode with ties to even
   :header-rows: 1

   * - Function
     - Rounding rule
     - Result
   * - :ref:`round <ccm-round>`
     - Always rounds to nearest with ties away from zero
     - 3.0
   * - :ref:`rint <ccm-rint>`
     - Uses the current mode and may raise ``FE_INEXACT``
     - 2.0
   * - :ref:`nearbyint <ccm-nearbyint>`
     - Uses the current mode without raising ``FE_INEXACT``
     - 2.0

.. doxygengroup:: nearest
   :content-only:
