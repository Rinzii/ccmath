Gain in decibels
================

To express a power ratio in decibels, take its base-10 logarithm and
multiply by 10. For an amplitude ratio, use a factor of 20 instead when
power is proportional to the square of the amplitude.

.. literalinclude:: ../../../examples/src/decibel_gain.cpp
   :language: cpp
   :start-at: double power_ratio_to_db
   :end-before: } // namespace
   :dedent: 1

Doubling the power gives about 3.01 dB. Doubling the amplitude under the
same conditions gives about 6.02 dB. A ratio of one gives 0 dB in either case.

:download:`Full example: decibel_gain.cpp <../../../examples/src/decibel_gain.cpp>`
