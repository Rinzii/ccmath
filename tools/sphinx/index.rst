CCMath documentation
====================

CCMath is a header-only math library for C++17 and later. Its functions follow
the naming of ``<cmath>`` and live in the ``ccm`` namespace.

.. _install:

Installation
------------

Start with a `CCMath release <https://github.com/Rinzii/ccmath/releases>`_ or
an existing checkout. Choose your build system below. The examples assume
your application has a ``main.cpp`` and use a Unix-like shell.

.. tab-set::

   .. tab-item:: CMake

      Place CCMath in ``vendor/ccmath``. In ``CMakeLists.txt``, add these
      lines after ``add_executable(main main.cpp)``:

      .. literalinclude:: _snippets/add-ccmath.cmake
         :language: cmake

      Build and run with Ninja:

      .. code-block:: console

         $ cmake -S . -B build -G Ninja
         $ cmake --build build
         $ ./build/main

   .. tab-item:: Meson

      Place CCMath in ``subprojects/ccmath``. Use it as a fallback dependency
      in your application's ``meson.build``:

      .. literalinclude:: ../../.github/ci/quality-consumer/meson.build
         :language: meson

      .. code-block:: console

         $ meson setup build
         $ meson compile -C build
         $ ./build/consumer

   .. tab-item:: Premake

      Place CCMath in ``subprojects/ccmath``. In ``premake5.lua``, include
      its script and call ``ccmath.use()`` in the project that uses it:

      .. literalinclude:: ../../.github/ci/quality-consumer/premake5.lua
         :language: lua

      .. code-block:: console

         $ premake5 gmake
         $ make config=release
         $ ./bin/consumer

For CMake's ``FetchContent`` or direct header use, see :doc:`get-started`.

Learn
-----

For a first example, take a square root at compile time and compute the
distance to a point from its coordinates:

.. literalinclude:: ../../README.md
   :language: cpp
   :start-after: ```cpp
   :end-before: ```

.. grid:: 1 1 2 2
   :gutter: 2

   .. grid-item-card:: Using CCMath

      * :doc:`Browse the gallery <gallery/index>`
      * :doc:`Measure distance between two points <gallery/distance>`
      * :doc:`Convert gain to decibels <gallery/gain>`

   .. grid-item-card:: Function reference

      * :doc:`Browse the public API <api>`
      * :doc:`Check accuracy and rounding <accuracy>`

Community and contributing
--------------------------

Ask a usage question on `Discord <https://discord.gg/p3mVxAbdmc>`_ or report
a bug in the `issue tracker <https://github.com/Rinzii/ccmath/issues>`_. To work
on the library itself, start with the :doc:`developer guide (internal) <developer/index>`.

.. toctree::
   :hidden:
   :maxdepth: 1

   Examples <gallery/index>
   api
   Accuracy <accuracy>
   get-started

.. toctree::
   :hidden:
   :caption: For contributors
   :maxdepth: 1

   Developer guide (internal) <developer/index>
