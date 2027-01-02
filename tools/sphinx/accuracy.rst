Accuracy and rounding
=====================

Check the overload first. For example, :cpp:func:`ccm::powl` returns
``long double``, but its intermediate precision depends on the platform.
The return type alone does not tell you how the result was computed.

Use the reports for the main branch to check a particular function:

* `Implementation status <https://github.com/Rinzii/ccmath/blob/main/docs/STATUS.md>`_ lists which functions are available.
* `Rounding modes <https://github.com/Rinzii/ccmath/blob/main/docs/ROUNDING_STATUS.md>`_ lists the modes covered for each function.
* `ULP measurements <https://github.com/Rinzii/ccmath/blob/main/docs/ULP_STATUS.md>`_ reports error in units of the last place. A measured maximum describes the inputs tested, not every possible input.
