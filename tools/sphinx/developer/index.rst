CCMath Developer Guide (internal)
=================================

This section is for contributors working on CCMath itself. The headers and
symbols described here are implementation details, not supported application
interfaces. For code that uses CCMath, see the :doc:`public API <../api>`.

Finding an implementation
-------------------------

Function-specific code lives beside its public header. Helpers shared across
families live under ``ccmath/__internal/``. See :doc:`dispatch` for a worked example.

Testing a change
----------------

For a regression, start with the smallest input that shows the bug. Name the
test for the behavior you expect. For example, a test for the sign of
``sqrt(-0.0)`` should check the sign bit: comparing the result to zero
cannot distinguish positive and negative zero.

Keep these tests under ``tests/src/``. Put oracle comparisons and expensive
conformance checks under ``tests/rigorous/``. A comparison with the platform
math library checks agreement, not correct rounding. See the
`test guide <https://github.com/Rinzii/ccmath/blob/main/tests/README.md>`_
and the `contributor guide <https://github.com/Rinzii/ccmath/blob/main/CONTRIBUTING.md>`_
for the build and test presets.

Building this site
------------------

From the repository root, with Doxygen on your path and a Python virtual
environment active, run:

.. code-block:: console

   $ python -m pip install -r tools/sphinx/requirements.txt
   $ doxygen Doxyfile
   $ doxygen tools/sphinx/Doxyfile.internal
   $ python -m sphinx -W -b html tools/sphinx out/sphinx-html

Open ``out/sphinx-html/index.html``. Edit the public header comments to update
API entries. The internal reference uses a separate Doxygen input list so
adding contributor notes does not expose internal symbols in the public API.

.. toctree::
   :hidden:
   :maxdepth: 1

   dispatch
