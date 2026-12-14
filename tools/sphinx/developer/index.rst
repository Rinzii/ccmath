CCMath Developer Guide
======================

This guide covers the implementation details of CCMath. The headers and
symbols in ``ccm::_internal`` can change between releases. For code that
uses CCMath, see the :doc:`public API <../api>`.

Source layout
-------------

Start with the overload in ``include/ccmath/math/``. For example,
``power/sqrt.hpp`` handles the argument type and chooses how to evaluate
the square root. Its builtin checks, runtime policy, and generic algorithm
live beside it in ``power/__sqrt/``.

Look under ``include/ccmath/__internal/`` for code shared across functions.
``math/`` contains algorithms shared by a family, ``support/`` contains
operations such as rounding and polynomial evaluation, and ``types/`` holds
numeric types such as ``DoubleDouble``.

.. toctree::
   :maxdepth: 1

   overloads
   dispatch
   floating-point
   polynomials
   errors

Testing a change
----------------

For a regression, start with the smallest input that shows the bug. Name the
test for the behavior you expect. For example, a test for the sign of
``sqrt(-0.0)`` should check the sign bit: comparing the result to zero
cannot distinguish positive and negative zero.

Add a file ending in ``_test.cpp`` under ``tests/src/math/`` in the matching family.
Tests for shared types and helpers go in ``internal/types/`` and
``internal/support/`` under that directory. Reconfigure after adding a file.
Run these commands from the repository root to build and run the unit tests.

.. code-block:: console

   $ cmake -S . -B out/dev -DCMAKE_BUILD_TYPE=Debug -DCCMATH_BUILD_TESTS=ON
   $ cmake --build out/dev --config Debug
   $ ctest --test-dir out/dev -C Debug -L simple --output-on-failure

A comparison with the platform math library checks agreement with that
implementation. For independent reference values, see the
`rigorous tests <https://github.com/Rinzii/ccmath/blob/main/tests/rigorous/README.md>`_.
The `test guide <https://github.com/Rinzii/ccmath/blob/main/tests/README.md>`_
explains how to register a new family. The
`contributor guide <https://github.com/Rinzii/ccmath/blob/main/CONTRIBUTING.md>`_
lists the build and test presets.

Building this site
------------------

Install Doxygen and activate a Python virtual environment. Run the following
commands from the repository root.

.. code-block:: console

   $ python -m pip install -r tools/sphinx/requirements.txt
   $ doxygen Doxyfile
   $ doxygen tools/sphinx/Doxyfile.internal
   $ python -m sphinx -W -b html tools/sphinx out/sphinx-html
   $ cmake -S . -B out/docs-build -DCCMATH_BUILD_TESTS=OFF -DCCMATH_BUILD_EXAMPLES=OFF
   $ python tools/check_documentation.py out/sphinx-html out/docs-build

Open ``out/sphinx-html/index.html``. The last two commands generate the version
header, check local links and compile the complete C++17 examples without
running them. Set ``CXX`` to select the compiler.

Documenting a function
----------------------

Keep each overload's brief description, parameters and return value in
the public header. Put the shared behavior, special cases and examples
in ``docs/api/``. For example, ``docs/api/pow.dox`` attaches the shared
material to the first overload of :ref:`ccm-pow`.

Sphinx groups overloads and precision variants on one page. For example,
``pow``, ``powf`` and ``powl`` share a page and an example. Functions in the
same header appear together in the category index. Edit the
header or the corresponding file in ``docs/api/`` and rebuild both Doxygen
and Sphinx. The files under ``tools/sphinx/functions/`` are generated.

To document another internal helper,
add its header to ``INPUT`` in ``tools/sphinx/Doxyfile.internal``. Select
the ``CCMath-internal`` project in the guide page that describes the helper.
For example, :doc:`dispatch` uses this directive to include the runtime policy.

.. code-block:: rst

   .. doxygenfunction:: ccm::_internal::rt::sqrt_rt
      :project: CCMath-internal

Rerun the internal Doxygen command after a header change. Sphinx reads
the resulting XML from ``out/doxygen-internal-xml/``. The public reference
uses ``out/doxygen-xml/`` from the root ``Doxyfile``.
