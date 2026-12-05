Other build options
===================

For CMake, Meson, and Premake setup and build commands, see
:ref:`Installation on the homepage <install>`.

Download with CMake
-------------------

Use the `FetchContent example <https://github.com/Rinzii/ccmath#installation>`_
to download CCMath during configuration instead of keeping a checkout in your
project. Set ``CCMATH_REVISION`` to the release tag or commit you want to use.

Use the headers directly
------------------------

Add CCMath's ``include`` directory to your compiler's header search path.
For example, to compile a source file named ``main.cpp`` with Clang or GCC:

.. code-block:: console

   $ c++ -std=c++17 -Ivendor/ccmath/include -c main.cpp

Include ``<ccmath/ccmath.hpp>`` for the main math functions. If you only
need one family, use its header instead. For example, :doc:`powers-and-roots`
lists the header for ``sqrt`` and ``hypot``.
