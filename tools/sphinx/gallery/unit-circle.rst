Coordinates on the unit circle
==============================

For an angle measured counterclockwise from the positive x-axis, the point
on the unit circle has coordinates ``(cos(angle), sin(angle))``. Both
functions take radians. This example keeps the angle in degrees as well so
the output table can use familiar labels.

.. literalinclude:: ../../../examples/src/unit_circle.cpp
   :language: cpp
   :start-at: for (auto const & angle
   :end-before: ccm::examples::section
   :dedent: 1

At 30 degrees the program prints a sine of 0.5 and a cosine of about 0.866.
Read the cosine column first if you want the point as an ``(x, y)`` pair.

:download:`Full example: unit_circle.cpp <../../../examples/src/unit_circle.cpp>`
