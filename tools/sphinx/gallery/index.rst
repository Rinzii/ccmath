Example gallery
===============

Choose a calculation to see the C++ code and what its result means. Each
example comes from a program in the CCMath repository.

Geometry and measurement
------------------------

.. grid:: 1 2 3 4
   :gutter: 2

   .. grid-item-card:: Distance between two points
      :link: distance
      :link-type: doc
      :img-top: ../_static/distance.svg
      :img-alt: A line between two points and its horizontal and vertical components
      :class-card: example-card

   .. grid-item-card:: Coordinates on the unit circle
      :link: unit-circle
      :link-type: doc
      :img-top: ../_static/unit-circle.svg
      :img-alt: A radius at 60 degrees projected onto the coordinate axes
      :class-card: example-card

   .. grid-item-card:: Gain in decibels
      :link: gain
      :link-type: doc
      :img-top: ../_static/gain.svg
      :img-alt: Power ratios of 1, 10, and 100 at 0, 10, and 20 decibels
      :class-card: example-card

Run the examples
----------------

From the root of a CCMath checkout, build the examples with CMake. For
example, on a system with a single-configuration generator:

.. code-block:: console

   $ cmake -S . -B build -DCCMATH_BUILD_EXAMPLES=ON -DCCMATH_BUILD_TESTS=OFF
   $ cmake --build build --target ccmath-example-hypot_distance
   $ ./build/examples/ccmath-example-hypot_distance

.. toctree::
   :hidden:

   distance
   unit-circle
   gain
