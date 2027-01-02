Other build options
===================

For CMake, including FetchContent, and the other build systems, see
:ref:`Installation on the homepage <install>`.

Use the headers directly
------------------------

Copy the entire ``include/ccmath`` folder beside your source file and use
``#include "ccmath/ccmath.hpp"``. All includes within the library are relative.
For example, you can rename that folder to ``mathlib`` and include just
``"mathlib/math/power/sqrt.hpp"``.

For angle-bracket includes, add the parent directory to your compiler's
header search path. With a checkout in ``vendor/ccmath``, use:

.. code-block:: console

   $ c++ -std=c++17 -Ivendor/ccmath/include -c main.cpp

Use the same CCMath options and target instruction set in every translation
unit. Both affect the inline definitions in the headers.

Include ``<ccmath/ccmath.hpp>`` for the main math functions. If you only
need one function, see the header listed on its page, for example
:doc:`functions/sqrt` or :doc:`functions/hypot`.
