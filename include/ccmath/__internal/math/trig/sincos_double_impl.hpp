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

#include "../../config/abi.hpp"
#include "../../cpp/cstdint.hpp"
#include "../../cpp/limits.hpp"
#include "../../cpp/type_traits.hpp"
#include "../../predef/attributes/always_inline.hpp"
#include "../../predef/likely.hpp"
#include "../../predef/optimization.hpp" // IWYU pragma: keep
#include "../../predef/unlikely.hpp"
#include "../../support/fp/fp_bits.hpp"
#include "../../support/fp/narrow_eval.hpp"
#include "../../support/fp/nearest_integer.hpp"
#include "../../support/fp/range_result.hpp"
#include "../../support/is_constant_evaluated.hpp"
#include "../../support/multiply_add.hpp"
#include "../../types/sign.hpp"
#include "../accel/scalar.hpp"
#include "../accel/simd.hpp"
#include "sincos_double_data.hpp"
#include "sincos_grid.hpp"
#include "sincos_payne_hanek.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace impl
	{
		namespace sincos_double_detail
		{
			using FPBits   = support::fp::FPBits<double>;
			namespace data = sincos_double_data;

			template <typename T>
			CCM_ALWAYS_INLINE constexpr T sincos_index(T scaled)
			{
				if constexpr (rt::ScalarMath<T>::has_native_rounding)
				{
					if (rt::use_native_math())
					{
						return rt::ScalarMath<T>::roundeven(scaled);
					}
				}

				return support::fp::nearest_integer_with_offset(scaled, T{0x1.8p52});
			}

			// Both grids use exact leading products. See tools/proofs/math/check_reduction.py.
			template <unsigned Divisor, bool Separate = false>
			CCM_ALWAYS_INLINE constexpr unsigned sincos_range_reduction_small(double x, double & u, double * tail = nullptr) noexcept
			{
				constexpr double scale	= 8.0 / Divisor;
				const double k			= sincos_index(x * (data::EIGHT_OVER_PI / scale));
				const auto index		= static_cast<unsigned>(static_cast<int>(k));
				const double residual	= x + k * (data::MPI[0] * scale);
				const double correction = k * (data::MPI[1] * scale);
				if (CCM_UNLIKELY(FPBits::abs_value(residual) < 2.0 * FPBits::abs_value(correction)))
				{
					// Cancellation makes this sum exact even near a multiple of pi/Divisor.
					const double h = residual + correction;
					const double d = k * (data::MPI_NEAR[0] * scale);
					const double e = k * (data::MPI_NEAR[1] * scale);
					const double v = support::fp::narrow_eval(h + d);
					u			   = support::fp::narrow_eval(v + e);
					if (tail != nullptr)
					{
						const double low = (h - v) + d;
						const double f	 = k * (data::MPI_NEAR[2] * scale);
						*tail			 = ((v - u) + e) + (low + f);
					}

					return index;
				}

				// Near a table endpoint k*MPI[2] can be hundreds of ulps of u, too large for a linear correction.
				if constexpr (Separate)
				{
					u = residual + k * ((data::MPI[1] + data::MPI[2]) * scale);
				}
				else
				{
					u = support::fp::narrow_eval(support::multiply_add(k, (data::MPI[1] + data::MPI[2]) * scale, residual));
				}

				if (tail != nullptr)
				{
					if constexpr (Separate)
					{
						*tail = ((residual - u) + correction) + k * (data::MPI[2] * scale);
					}
					else
					{
						*tail = support::multiply_add(k, data::MPI[2] * scale, (residual - u) + correction);
					}
				}

				return index;
			}

			struct PolynomialValues
			{
				double sine;
				double cosine;
			};

			template <typename Pack>
			[[nodiscard]] inline PolynomialValues packed_polynomials(double z, const double (&coeff)[4][2]) noexcept
			{
				const auto v	= Pack::splat(z);
				const auto low	= multiply_add(v, Pack::load(coeff[1]), Pack::load(coeff[0]));
				const auto high = multiply_add(v, Pack::load(coeff[3]), Pack::load(coeff[2]));
				double pair[2]{};
				multiply_add(v * v, high, low).store(pair);
				return {pair[0], pair[1]};
			}

			template <typename Pack = simd::NativePack<double>>
			[[nodiscard]] constexpr PolynomialValues polynomials(double z, const double (&coeff)[4][2]) noexcept
			{
				if constexpr (Pack::lanes == 2 && Pack::has_fma == rt::use_fused_multiply_add)
				{
					if (rt::use_native_math())
					{
						return packed_polynomials<Pack>(z, coeff);
					}
				}

				const auto eval = [z, &coeff](unsigned lane)
				{
					const double low  = support::multiply_add(z, coeff[1][lane], coeff[0][lane]);
					const double high = support::multiply_add(z, coeff[3][lane], coeff[2][lane]);
					return support::multiply_add(z * z, high, low);
				};

				return {eval(0), eval(1)};
			}

			// Keep the low part of the angle near multiples of pi/2.
			template <bool IsSin, typename T>
			[[nodiscard]] constexpr T wide_sincos(T x) noexcept
			{
				const support::fp::FPBits<T> bits(x);
				if (!bits.is_finite())
				{
					return support::fp::trig_nonfinite_result<T>(x);
				}

				T r = x;
				T lo{};
				unsigned phase = IsSin ? 0U : 1U;
				if (bits.get_exponent() >= -1)
				{
					phase += sincos_ph::finish_reduction<2>(sincos_ph::half_pi_product<256>(bits), bits.is_neg(), r, &lo);
				}

				const unsigned lane		 = phase & 1U;
				const T z				 = r * r;
				constexpr unsigned terms = cpp::numeric_limits<T>::digits <= 64 ? 11 : 17;
				T p						 = data::WIDE_POLY[terms - 1][lane];

				for (unsigned j = terms - 1; j != 0; --j)
				{
					p = data::WIDE_POLY[j - 1][lane] + z * p;
				}

				const T value = lane == 0 ? r : T{1};
				const T corr  = lane == 0 ? lo + r * z * p : z * p - r * lo;
				return (phase & 2U) != 0 ? -value - corr : value + corr;
			}

			// A quarter turn lets sine and cosine share the reconstruction.
			template <bool IsSin>
			[[nodiscard]] CCM_ALWAYS_INLINE constexpr float table_float(unsigned k, double r) noexcept
			{
				const auto & p	= data::SINCOS.values[(k + (IsSin ? 0U : 16U)) & 63U];
				const double z	= r * r;
				const auto & c	= data::SINCOSF_REDUCED;
				const double sp = c[0][0] + z * c[0][1];
				const double cp = c[1][0] + z * c[1][1];
				const double br = p.cos_hi * r;
				return static_cast<float>(p.sin_hi + (br + z * (p.sin_hi * cp + br * sp)));
			}

			template <bool IsSin, typename T>
			[[nodiscard]] CCM_ALWAYS_INLINE constexpr T sincos_eval(T x) noexcept
			{
				using Bits = support::fp::FPBits<T>;
				const Bits bits(x);
				const auto mag		 = bits.abs().uintval();
				constexpr int digits = cpp::numeric_limits<T>::digits;
				constexpr T tiny	 = digits <= 24 ? 0x1p-13F : (digits <= 53 ? 0x1p-27F : (digits <= 64 ? 0x1p-33F : 0x1p-58F));

				if constexpr (cpp::is_same_v<T, float>)
				{
					constexpr auto first = Bits(tiny).uintval() + 1U;
					if (mag - first < Bits(0.5f).uintval() - Bits(tiny).uintval())
					{
						const double a = x;
						const double z = a * a;
						const auto & c = data::SINCOSF_SMALL[IsSin ? 0 : 1];
						const double p = (c[0] + z * c[1]) + (z * z) * (c[2] + z * c[3]);
						if constexpr (IsSin)
						{
							return static_cast<float>(a + (a * z) * p);
						}
						else
						{
							return static_cast<float>(1.0 + z * p);
						}
					}

					if (CCM_LIKELY(mag - (Bits(0.5f).uintval() + 1U) < Bits(8.f).uintval() - Bits(0.5f).uintval()))
					{
						// At this bias the spacing is 2^-12. Dropping seven bits selects a 1/32 cell.
						const float shifted = support::fp::narrow_eval(x + 0x1.81008p+11f);
						const auto key		= (Bits(shifted).uintval() >> 7) & 1023U;
						const auto & entry	= data::GRID.values[key];
						const double r		= static_cast<double>(x) - data::GRID.center[key];

						// At a zero of the high word the low word holds the distance to the root.
						const double a	= IsSin ? entry.sin_hi + entry.sin_lo : entry.cos_hi + entry.cos_lo;
						const double b	= IsSin ? entry.cos_hi : -entry.sin_hi;
						const double z	= r * r;
						const double br = b * r;
						const auto & c	= data::SINCOSF_REDUCED;
						const double sp = support::multiply_add(z, c[0][1], c[0][0]);
						const double cp = support::multiply_add(z, c[1][1], c[1][0]);
						const double p	= support::multiply_add(br, sp, a * cp);
						return static_cast<float>(support::multiply_add(z, p, a + br));
					}

					if (CCM_LIKELY(mag - first < Bits(0x1p18f).uintval() - first))
					{
						// Two words suffice near a zero for binary32 inputs. See tools/proofs/math/trig/sincosf.py.
						constexpr double hi = data::MPI[0] * 0.25;
						constexpr double lo = (data::MPI[1] + data::MPI[2]) * 0.25;
						const double v		= x;
						const double k		= sincos_index(v * (data::EIGHT_OVER_PI * 4.0));
						const auto index	= static_cast<unsigned>(static_cast<int>(k));
						const double r		= (v + k * hi) + k * lo;
						return table_float<IsSin>(index, r);
					}
				}

				if constexpr (digits == 53)
				{
					constexpr auto first = Bits(tiny).uintval() + 1U;
					constexpr auto half	 = Bits(T{0.5}).uintval();
					if (mag - first < half - Bits(tiny).uintval())
					{
						const double a	= static_cast<double>(x);
						const double z	= a * a;
						const double z2 = z * z;
						const auto & c	= data::SMALL[IsSin ? 0 : 1];
						const double p	= ((c[0] + z * c[1]) + z2 * (c[2] + z * c[3])) + (z2 * z2) * (c[4] + z * c[5]);
						if constexpr (IsSin)
						{
							return static_cast<T>(support::multiply_add(a * z, p, a));
						}
						else
						{
							return static_cast<T>(support::multiply_add(z, p, 1.0));
						}
					}

					if (CCM_LIKELY(mag - (half + 1U) < Bits(T{8}).uintval() - half))
					{
						// The bias adds half a cell plus 256 indices. The low 20 bits fall below the 1/32 grid.
						const double v		 = static_cast<double>(x);
						const double shifted = support::fp::narrow_eval(v + 0x1.800001008p+27);
						const auto key		 = static_cast<cpp::uint32_t>(FPBits(shifted).uintval()) >> 20;
						const auto & entry	 = data::GRID.values[key];
						const double r		 = v - data::GRID.center[key];
						const double a		 = IsSin ? entry.sin_hi : entry.cos_hi;
						const double b		 = IsSin ? entry.cos_hi : -entry.sin_hi;
						const double a_lo	 = IsSin ? entry.sin_lo : entry.cos_lo;
						const double b_lo	 = IsSin ? entry.cos_lo : -entry.sin_lo;
						const double br		 = b * r;
						const double z		 = r * r;
						const auto poly		 = polynomials(z, data::POLY);

						// Near a root, retain the addition residual and the low table value until the final rounding.
						const double h = a + br;
						const double p = support::multiply_add(br, poly.sine, a * poly.cosine);
						const double q = a_lo + support::multiply_add(z, p, r * b_lo) + ((a - h) + br);
						return static_cast<T>(h + q);
					}
				}

				if (CCM_UNLIKELY(mag <= Bits(tiny).uintval()))
				{
					if (mag == 0)
					{
						return IsSin ? x : T{1};
					}

					return IsSin ? support::fp::round_with_small_correction(x, bits.is_neg() ? types::Sign::POS : types::Sign::NEG)
								 : support::fp::round_with_small_correction(T{1}, types::Sign::NEG);
				}

				if constexpr (digits > 53)
				{
					return wide_sincos<IsSin>(x);
				}
				else if constexpr (cpp::is_same_v<T, float>)
				{
					if (!bits.is_finite())
					{
						return support::fp::trig_nonfinite_result<T>(x);
					}

					double r{};
					const auto k = sincos_ph::payne_hanek_reduce<32>(x, r);
					return table_float<IsSin>(k, r);
				}
				else
				{
					double r{}, lo{};
					unsigned k{};

					if (CCM_LIKELY(mag < Bits(T{0x1p18}).uintval()))
					{
						k = sincos_range_reduction_small<32>(static_cast<double>(x), r, &lo);
					}
					else
					{
						if (!bits.is_finite())
						{
							return support::fp::trig_nonfinite_result<T>(x);
						}

						k = sincos_ph::payne_hanek_reduce<32>(static_cast<double>(x), r, &lo);
					}

					const auto & p			= data::SINCOS.values[(k + (IsSin ? 0U : 16U)) & 63U];
					const double z			= r * r;
					const double br			= p.cos_hi * r;
					const auto poly			= polynomials(z, data::POLY);
					const double tail_value = p.sin_lo + (p.cos_lo * r + p.cos_hi * lo);
					const double corr		= tail_value + z * (p.sin_hi * poly.cosine + br * poly.sine);

					const double sum = p.sin_hi + br;
					return static_cast<T>(sum + (((p.sin_hi - sum) + br) + corr));
				}
			}
		} // namespace sincos_double_detail
	} // namespace impl

CCM_END_INTERNAL_NAMESPACE

/// \endcond
