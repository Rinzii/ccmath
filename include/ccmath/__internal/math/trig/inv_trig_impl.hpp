/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

// Float/double inverse trig adapted from LLVM-libc (acosf.h, inv_trigf_utils.h).

#pragma once

#include "../../../math/power/__sqrt/kernel.hpp"
#include "../../../math/power/__sqrt/policy.hpp"
#include "../../config/abi.hpp"
#include "../../cpp/cstdint.hpp"
#include "../../cpp/limits.hpp"
#include "../../cpp/type_traits.hpp"
#include "../../predef/attributes/always_inline.hpp"
#include "../../predef/likely.hpp"
#include "../../predef/unlikely.hpp"
#include "../../support/fenv/fenv_support.hpp"
#include "../../support/fenv/host_fenv.hpp"
#include "../../support/fp/fp_bits.hpp"
#include "../../support/fp/range_result.hpp"
#include "../../support/is_constant_evaluated.hpp"
#include "../extended_precision.hpp"
#include "asin_table.hpp"
#include "inv_trig_data.hpp"

#include <cerrno>

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace impl
	{
		namespace inv_trig_detail
		{
			// hi is on the same 2^-40 grid as the high words in ASIN_CELLS.
			inline constexpr double ASIN_PI_HI = 0x1.921fb54443p0;
			inline constexpr double ASIN_PI_LO = -0x1.73dcb3b399d74p-43;
			inline constexpr double SIGNS[]	   = {1.0, -1.0};

			template <cpp::size_t N>
			[[nodiscard]] CCM_ALWAYS_INLINE constexpr double asin_poly(double z, const double (&p)[N]) noexcept
			{
				static_assert(N == 11 || N == 13);
				const double z2 = z * z;
				const double z4 = z2 * z2;
				const double z8 = z4 * z4;
				const double a	= (p[0] + z * p[1]) + z2 * (p[2] + z * p[3]);
				const double b	= (p[4] + z * p[5]) + z2 * (p[6] + z * p[7]);
				const double c	= p[8] + z * p[9];
				if constexpr (N == 11)
				{
					return (a + z4 * b) + z8 * (c + z2 * p[10]);
				}
				else
				{
					return (a + z4 * b) + z8 * ((c + z2 * (p[10] + z * p[11])) + z4 * p[12]);
				}
			}

			// Keeping 26 bits makes ASIN_PI_HI - head exact for 2^-27 <= |x| <= 1/2.
			[[nodiscard]] CCM_ALWAYS_INLINE constexpr double asin_head(double x) noexcept
			{
				using Bits = support::fp::FPBits<double>;
				return Bits(static_cast<cpp::uint64_t>(Bits(x).uintval() & 0xfffffffff8000000ULL)).get_val();
			}

			// The high word of 1 - |x| selects the cell independently of the rounding mode.
			template <bool Cosine>
			[[nodiscard]] CCM_ALWAYS_INLINE constexpr double asin_cell(double a, double sign) noexcept
			{
				const auto word	  = static_cast<unsigned>(support::fp::FPBits<double>(1.0 - a).uintval() >> 32);
				const unsigned j  = (0x3fe08000U - word) >> 16;
				const auto & cell = ASIN_CELLS[j];
				const auto & p	  = cell.coeff;
				const double z	  = a - cell.center;
				const double z2	  = z * z;
				const double z4	  = z2 * z2;
				const double low  = (p[0] + z * p[1]) + z2 * (p[2] + z * p[3]);
				const double high = (p[4] + z * p[5]) + z2 * (p[6] + z * p[7]);
				const double poly = low + z4 * high;
				if constexpr (Cosine)
				{
					return (ASIN_PI_HI - sign * cell.hi) + ((ASIN_PI_LO - sign * cell.lo) - (sign * z) * poly);
				}
				else
				{
					return sign * cell.hi + (sign * cell.lo + (sign * z) * poly);
				}
			}

			// Use acos(a) = 2*asin(sqrt((1-a)/2)) to avoid cancellation near one.
			template <bool Cosine>
			[[nodiscard]] CCM_ALWAYS_INLINE constexpr float asin_float(double a, bool outer, unsigned neg) noexcept
			{
				const double z			 = outer ? (1.0 - a) * 0.5 : a * a;
				const double r			 = outer ? (support::is_constant_evaluated() ? gen::sqrt_gen(z) : rt::sqrt_unchecked(z)) : a;
				const double poly		 = asin_poly(z, inv_trig_data::k_asinf_coeffs);
				const double arc		 = r + (r * z) * poly;
				constexpr double half_pi = 0x1.921fb54442d18p0;
				const double sign		 = SIGNS[neg];
				if constexpr (Cosine)
				{
					return static_cast<float>(outer ? (neg ? 2 * half_pi - 2 * arc : 2 * arc) : half_pi - sign * arc);
				}
				else
				{
					return static_cast<float>(sign * (outer ? half_pi - 2 * arc : arc));
				}
			}

			// Recover the root residual from the exact difference u - h*h before subtracting from pi/2.
			template <bool Cosine>
			[[nodiscard]] CCM_ALWAYS_INLINE constexpr double asin_endpoint(double a, bool neg) noexcept
			{
				const double u	   = (1.0 - a) * 0.5;
				const double r	   = support::is_constant_evaluated() ? gen::sqrt_gen(u) : rt::sqrt_unchecked(u);
				const double h	   = asin_head(r);
				const double delta = (u - h * h) / (r + h);
				const double tail  = delta + (r * u) * asin_poly(u, inv_trig_data::k_asin_coeffs);
				if constexpr (Cosine)
				{
					return neg ? 2 * ((ASIN_PI_HI - h) + (ASIN_PI_LO - tail)) : 2 * (h + tail);
				}
				else
				{
					const double head = ASIN_PI_HI - 2 * h;
					const double rest = ASIN_PI_LO - 2 * tail;
					return neg ? -head - rest : head + rest;
				}
			}

			template <bool Cosine, typename T>
			[[nodiscard]] CCM_ALWAYS_INLINE constexpr T asin_acos(T x) noexcept
			{
				using Bits = support::fp::FPBits<T>;
				using Eval = cpp::common_type_t<T, double>;
				const Bits bits(x);
				constexpr int digits = cpp::numeric_limits<T>::digits;
				constexpr Eval hi	 = Eval(0x1.921fb54442p0L);
				constexpr Eval lo	 = Eval(0x1.a308d313198a2e03707344a40938p-41L);
				if constexpr (digits == 24 || digits == 53)
				{
					const auto ax = bits.abs().uintval();

					// The cubic correction is below half a spacing even for subnormals.
					constexpr auto lower = Bits(T(digits == 24 ? 0x1p-12 : 0x1p-27)).uintval();
					if (ax < lower)
					{
						if constexpr (Cosine)
						{
							return static_cast<T>(hi + (lo - static_cast<Eval>(x)));
						}
						else
						{
							return support::fp::round_with_small_correction(x, bits.sign());
						}
					}

					constexpr auto half = Bits(T(0.5)).uintval();
					if constexpr (digits == 24)
					{
						if (CCM_LIKELY(ax < Bits(T(1)).uintval()))
						{
							return asin_float<Cosine>(Bits::abs_value(x), ax > half, static_cast<unsigned>(bits.uintval() >> 31));
						}
					}
					else
					{
						if (CCM_LIKELY(ax <= Bits(T(0x1.fp-1)).uintval()))
						{
							if (ax <= half)
							{
								const double v	  = static_cast<double>(x);
								const double z	  = v * v;
								const double tail = (v * z) * asin_poly(z, inv_trig_data::k_asin_coeffs);
								if constexpr (Cosine)
								{
									const double h = asin_head(v);
									return (ASIN_PI_HI - h) + (ASIN_PI_LO - ((v - h) + tail));
								}
								else
								{
									return v + tail;
								}
							}

							return asin_cell<Cosine>(static_cast<double>(Bits::abs_value(x)), SIGNS[bits.uintval() >> 63]);
						}
					}
				}

				if (CCM_UNLIKELY(bits.is_nan()))
				{
					return support::fp::nan_from_inputs(x);
				}

				const Eval a = bits.abs().get_val();
				if (CCM_UNLIKELY(bits.abs().uintval() > Bits(T(1)).uintval()))
				{
					support::fenv::report_error(EDOM, CCM_FE_INVALID);
					return Bits::quiet_nan().get_val();
				}

				if (CCM_UNLIKELY(bits.abs().uintval() == Bits(T(1)).uintval()))
				{
					if constexpr (Cosine)
					{
						return bits.is_neg() ? static_cast<T>(Eval{2} * (hi + lo)) : T{0};
					}
					else
					{
						return static_cast<T>(bits.is_neg() ? -hi - lo : hi + lo);
					}
				}

				if constexpr (digits <= 53)
				{
					return static_cast<T>(asin_endpoint<Cosine>(static_cast<double>(a), bits.is_neg()));
				}
				else
				{
					if (bits.get_exponent() < -(digits + 1) / 2)
					{
						if constexpr (Cosine)
						{
							return static_cast<T>(hi + (lo - static_cast<Eval>(x)));
						}
						else
						{
							return support::fp::round_with_small_correction(x, bits.sign());
						}
					}

					constexpr extended::Pair half_pi{hi, lo};
					if (a <= 0.5L)
					{
						const Eval tail = inv_trig_data::inverse_tail<false>(x);
						return Cosine ? extended::add(half_pi, {-x, -tail}).hi : x + tail;
					}

					const Eval radicand	  = (Eval{1} - a) * 0.5L;
					const Eval root		  = support::is_constant_evaluated() ? gen::sqrt_gen(radicand) : rt::sqrt_unchecked(radicand);
					const auto residual	  = extended::add({radicand, 0.0L}, extended::product(-root, root));
					const Eval correction = residual.hi / (Eval{2} * root);
					const Eval tail		  = correction + inv_trig_data::inverse_tail<false>(root);

					if constexpr (Cosine)
					{
						return Eval{2} * (bits.is_neg() ? extended::add(half_pi, {-root, -tail}).hi : root + tail);
					}
					else
					{
						const auto angle = extended::add(half_pi, {-Eval{2} * root, -Eval{2} * tail});
						return bits.is_neg() ? -angle.hi : angle.hi;
					}
				}
			}

		} // namespace inv_trig_detail

		template <typename T>
		CCM_ALWAYS_INLINE constexpr T acos_impl(T x) noexcept
		{
			return inv_trig_detail::asin_acos<true>(x);
		}

		template <typename T>
		CCM_ALWAYS_INLINE constexpr T asin_impl(T x) noexcept
		{
			return inv_trig_detail::asin_acos<false>(x);
		}
	} // namespace impl

CCM_END_INTERNAL_NAMESPACE

/// \endcond
