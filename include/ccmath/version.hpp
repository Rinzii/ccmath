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
 * \file
 * \ingroup version
 * \brief Version macros for ccmath/version.hpp.
 */

#ifndef CCMATH_VERSION_HPP
#define CCMATH_VERSION_HPP

/**
 * \defgroup version Version macros
 * \{
 */

/**
 * \brief Major version number.
 * \hideinitializer
 */
#define CCMATH_VERSION_MAJOR 0

/**
 * \brief Minor version number.
 * \hideinitializer
 */
#define CCMATH_VERSION_MINOR 4

/**
 * \brief Patch version number.
 * \hideinitializer
 */
#define CCMATH_VERSION_PATCH 0

#define CCMATH_ABI_VERSION 1

/**
 * \brief Packs a version into an integer for comparison.
 * \param MAJOR Major version number.
 * \param MINOR Minor version number from 0 to 999.
 * \param PATCH Patch version number from 0 to 999.
 * \return The packed version number.
 */
#define CCMATH_TO_VERSION(MAJOR, MINOR, PATCH) ((MAJOR) * 1000000 + (MINOR) * 1000 + (PATCH))

/**
 * \brief Packed version number.
 */
#define CCMATH_VERSION CCMATH_TO_VERSION(CCMATH_VERSION_MAJOR, CCMATH_VERSION_MINOR, CCMATH_VERSION_PATCH)

/**
 * \}
 */

#endif // CCMATH_VERSION_HPP
