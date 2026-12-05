Distance between two points
===========================

How far is a target from a sensor? For the distance in the plane, subtract
one position from the other along each axis and pass the differences to
:cpp:func:`ccm::hypot`.

.. literalinclude:: ../../../examples/src/hypot_distance.cpp
   :language: cpp
   :start-at: double planar_distance
   :end-before: double spatial_distance
   :dedent: 1

For the positions below, the planar distance is about 27.04.
Including their difference in height gives a spatial distance of about 27.46.
The program computes that second distance using ``fma`` and ``sqrt``.

.. literalinclude:: ../../../examples/src/hypot_distance.cpp
   :language: cpp
   :start-at: Vec3 const kSensor
   :end-at: Vec3 const kTarget
   :dedent: 1

:download:`Full example: hypot_distance.cpp <../../../examples/src/hypot_distance.cpp>`
