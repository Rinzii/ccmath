/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#pragma once

#include "ccmath/__internal/config/long_double_format.hpp"
#include "ccmath/__internal/config/powl_policy.hpp"
#include "ccmath/__internal/support/fp/fp_bits.hpp"
#include "ccmath/math/compare/isnan.hpp"
#include "ccmath/math/power/__pow/powl.hpp"

#include <cmath>
#include <cstdint>

namespace ccm::test::oracle
{
	enum class PowlImplementationPath
	{
		Ld64DoubleAlias,
		Ld80SpecialCase,
		Ld80ExactSubnormal,
		Ld80BoundedInteger,
		Ld80GeneralFinite,
		Ld80ReducedPrecisionFallback,
		Ld80Unsupported,
		Ld128Native,
		UnknownReducedPrecisionFallback,
		UnknownUnsupported,
	};

	constexpr bool powl_path_is_reduced_precision(PowlImplementationPath path) noexcept
	{
		using Path = PowlImplementationPath;
		return path == Path::Ld80ReducedPrecisionFallback || path == Path::UnknownReducedPrecisionFallback;
	}

	constexpr bool powl_path_is_native_phase1(PowlImplementationPath path) noexcept
	{
		using Path = PowlImplementationPath;
		return path == Path::Ld64DoubleAlias || path == Path::Ld80SpecialCase || path == Path::Ld80ExactSubnormal || path == Path::Ld80BoundedInteger ||
			   path == Path::Ld80GeneralFinite || path == Path::Ld128Native;
	}

	constexpr const char * powl_path_name(PowlImplementationPath path) noexcept
	{
		switch (path)
		{
		case PowlImplementationPath::Ld64DoubleAlias				: return "ld64_double_alias";
		case PowlImplementationPath::Ld80SpecialCase				: return "ld80_special_case";
		case PowlImplementationPath::Ld80ExactSubnormal				: return "ld80_exact_subnormal";
		case PowlImplementationPath::Ld80BoundedInteger				: return "ld80_bounded_integer";
		case PowlImplementationPath::Ld80GeneralFinite				: return "ld80_general_finite";
		case PowlImplementationPath::Ld80ReducedPrecisionFallback	: return "ld80_reduced_precision_fallback";
		case PowlImplementationPath::Ld80Unsupported				: return "ld80_unsupported";
		case PowlImplementationPath::Ld128Native					: return "ld128_native";
		case PowlImplementationPath::UnknownReducedPrecisionFallback: return "unknown_reduced_precision_fallback";
		case PowlImplementationPath::UnknownUnsupported				: return "unknown_unsupported";
		}
		return "unknown_unsupported";
	}

	namespace powl_path_detail
	{
		constexpr bool is_ld80_special_case_route(long double base, long double exp) noexcept
		{
			if (exp == 0.0L)
			{
				return true;
			}

			if (base == 1.0L)
			{
				return true;
			}

			if (ccm::isnan(base) || ccm::isnan(exp))
			{
				return true;
			}

			using FPBits_t = _internal::support::fp::FPBits<long double>;
			const FPBits_t base_bits(base);
			const FPBits_t exp_bits(exp);

			if (base_bits.is_zero())
			{
				return true;
			}

			if (base_bits.is_inf())
			{
				return true;
			}

			if (exp_bits.is_inf())
			{
				return true;
			}

			if (base_bits.is_neg() && !_internal::gen::internal::powl_bits::is_integer(exp))
			{
				return true;
			}

			return false;
		}

		constexpr PowlImplementationPath classify_ld80_path(long double base, long double exp) noexcept
		{
			if (is_ld80_special_case_route(base, exp))
			{
				return PowlImplementationPath::Ld80SpecialCase;
			}

			using Bits = _internal::support::fp::FPBits<long double>;
			if (_internal::gen::impl::internal::impl::pow_int_detail::exact_tiny_power(Bits(base), exp))
			{
				return PowlImplementationPath::Ld80ExactSubnormal;
			}

			std::int64_t ignored = 0;
			if (_internal::gen::internal::powl_bits::try_bounded_integer(Bits(base), Bits(exp), ignored))
			{
				return PowlImplementationPath::Ld80BoundedInteger;
			}

			return PowlImplementationPath::Ld80GeneralFinite;
		}

	} // namespace powl_path_detail

	constexpr PowlImplementationPath classify_powl_gen_path(long double base, long double exp) noexcept
	{
		using Format = _internal::config::LongDoubleFormat;
		switch (_internal::config::detect_long_double_format())
		{
		case Format::eDouble	   : return PowlImplementationPath::Ld64DoubleAlias;
		case Format::eX87Extended  : return powl_path_detail::classify_ld80_path(base, exp);
		case Format::eIEEEBinary128: return PowlImplementationPath::Ld128Native;
		case Format::eUnknown:
			return _internal::config::reduced_precision_powl_fallback_enabled() ? PowlImplementationPath::UnknownReducedPrecisionFallback
																				: PowlImplementationPath::UnknownUnsupported;
		}
		return PowlImplementationPath::UnknownUnsupported;
	}

} // namespace ccm::test::oracle
