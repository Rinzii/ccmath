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
 * \file ccmath/math/basic.hpp
 * \brief Absolute values, extrema, remainders, fused multiply-add, and NaN construction.
 * \see ccm::abs, ccm::fmax, ccm::fmod, ccm::fma, ccm::nan
 */

#pragma once

/**
 * \defgroup basic Basic operations
 * \brief Absolute values, extrema, remainders, fused multiply-add, and NaN construction.
 *
 * Include \c ccmath/math/basic.hpp for the whole family.
 */

#include "basic/fabs.hpp"
#include "basic/fdim.hpp"
#include "basic/fma.hpp"
#include "basic/fmod.hpp"
#include "basic/max.hpp"
#include "basic/min.hpp"
#include "basic/nan.hpp"
#include "basic/remainder.hpp"
#include "basic/remquo.hpp"
