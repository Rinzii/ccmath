/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

/**
 * \file ccmath/ccmath.hpp
 * \brief Includes the public math functions in namespace ccm.
 *
 * Include \c ccmath/math/numbers.hpp separately for mathematical constants.
 * The extension headers are under \c ccmath/ext.
 */

#pragma once

#include "__internal/config/abi.hpp"
#include "math/basic.hpp"
#include "math/compare.hpp"
#include "math/expo.hpp"
#include "math/fmanip.hpp"
#include "math/hyper.hpp"
#include "math/misc/erf.hpp"
#include "math/misc/erfc.hpp"
#include "math/misc/gamma.hpp"
#include "math/misc/lerp.hpp"
#include "math/misc/lgamma.hpp"
#include "math/nearest.hpp"
#include "math/power.hpp"
#include "math/special.hpp"
#include "math/trig.hpp"

CCM_BEGIN_NAMESPACE
	inline constexpr unsigned abi_version = CCMATH_ABI_VERSION;
CCM_END_NAMESPACE
