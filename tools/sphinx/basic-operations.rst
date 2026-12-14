Basic operations
================

.. cpp:namespace:: ccm

.. doxygengroup:: basic
   :desc-only:

.. list-table:: Remainders for 7 divided by 2
   :header-rows: 1

   * - Function
     - How it rounds the quotient
     - Result
   * - :ref:`fmod <ccm-fmod>`
     - Toward zero (3)
     - 1
   * - :ref:`remainder <ccm-remainder>`
     - To nearest, ties to even (4)
     - −1
   * - :ref:`remquo <ccm-remquo>`
     - To nearest, ties to even (4)
     - Returns −1 and stores 4 in ``*quo``

``remquo`` stores only the signed low bits of the quotient.

.. doxygengroup:: basic
   :content-only:
