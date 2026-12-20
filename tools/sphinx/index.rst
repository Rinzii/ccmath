CCMath documentation
====================

CCMath is a header-only math library for C++17 and later. Its functions follow
the naming of ``<cmath>`` and live in the ``ccm`` namespace.

.. _install:

Installation
------------

Choose your build system. These examples use a source file named ``main.cpp``.

.. tab-set::

   .. tab-item:: CMake

      Add one of these blocks after ``add_executable(main main.cpp)``.

      **Local checkout** uses the copy in ``subprojects/ccmath``.

      .. literalinclude:: ../../README.md
         :language: cmake
         :start-at: add_subdirectory(subprojects/ccmath)
         :end-before: ```

      **FetchContent** downloads a `CCMath release <https://github.com/Rinzii/ccmath/releases>`_
      when you configure the project.

      .. literalinclude:: ../../README.md
         :language: cmake
         :start-at: include(FetchContent)
         :end-before: ```

      Build and run with Ninja:

      .. code-block:: console

         $ cmake -S . -B build -G Ninja
         $ cmake --build build
         $ ./build/main

   .. tab-item:: MSBuild

      Import the property sheet in your .vcxproj after Microsoft.Cpp.props.

      .. literalinclude:: ../../README.md
         :language: xml
         :start-after: ```xml
         :end-before: ```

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

   .. tab-item:: Bazel

      Add the local dependency in MODULE.bazel.

      .. literalinclude:: ../../README.md
         :language: python
         :start-after: ```python
         :end-before: ```

      Use the ccmath helper in BUILD.bazel to apply the selected compiler flags.

      .. literalinclude:: ../../README.md
         :language: python
         :start-after: ```starlark
         :end-before: ```

      .. code-block:: console

         $ bazel run //:main

For direct header use, see :doc:`get-started`.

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
      * :doc:`Use deterministic mode <deterministic>`

Community and contributing
--------------------------

Ask a usage question on `Discord <https://discord.gg/p3mVxAbdmc>`_ or report
a bug in the `issue tracker <https://github.com/Rinzii/ccmath/issues>`_. To work
on the library itself, start with the :doc:`developer guide <developer/index>`.

.. toctree::
   :hidden:
   :maxdepth: 1

   api
   Accuracy <accuracy>
   deterministic
   Examples <gallery/index>
   Build options <get-started>

.. toctree::
   :hidden:
   :caption: For contributors
   :maxdepth: 1

   Developer guide <developer/index>
