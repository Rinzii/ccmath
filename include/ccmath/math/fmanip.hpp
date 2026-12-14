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
 * \file ccmath/math/fmanip.hpp
 * \brief Sign transfer, decomposition, scaling, and adjacent representable values.
 * \see ccm::copysign, ccm::frexp, ccm::ldexp, ccm::nextafter
 */

#pragma once

/**
 * \defgroup fmanip Floating-point manipulation
 * \brief Sign transfer, decomposition, scaling, and adjacent representable values.
 *
 * Include \c ccmath/math/fmanip.hpp for the whole family.
 */

#include "fmanip/copysign.hpp"
#include "fmanip/frexp.hpp"
#include "fmanip/ilogb.hpp"
#include "fmanip/ldexp.hpp"
#include "fmanip/logb.hpp"
#include "fmanip/modf.hpp"
#include "fmanip/nextafter.hpp"
#include "fmanip/nextdown.hpp"
#include "fmanip/nexttoward.hpp"
#include "fmanip/nextup.hpp"
#include "fmanip/scalbn.hpp"
