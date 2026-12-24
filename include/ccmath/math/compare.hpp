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
 * \file ccmath/math/compare.hpp
 * \brief Floating-point categories, signs, and ordered and unordered comparisons.
 * \see ccm::fpclassify, ccm::signbit, ccm::isless, ccm::isunordered
 */

#pragma once

/**
 * \defgroup compare Classification and comparison
 * \brief Floating-point categories, signs, and ordered and unordered comparisons.
 *
 * Include \c ccmath/math/compare.hpp for the whole family.
 */

#include "compare/fpclassify.hpp"
#include "compare/isfinite.hpp"
#include "compare/isgreater.hpp"
#include "compare/isgreaterequal.hpp"
#include "compare/isinf.hpp"
#include "compare/isless.hpp"
#include "compare/islessequal.hpp"
#include "compare/islessgreater.hpp"
#include "compare/isnan.hpp"
#include "compare/isnormal.hpp"
#include "compare/issubnormal.hpp"
#include "compare/isunordered.hpp"
#include "compare/signbit.hpp"
