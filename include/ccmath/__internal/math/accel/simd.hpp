#pragma once

#include "../../config/arch/check_simd_support.hpp"
#include "../../support/fp/fp_bits.hpp"
#include "simd/pack.hpp"
#include "simd/scalar.hpp"

#ifdef CCMATH_HAS_SIMD_NEON64
	#include "simd/neon.hpp"
#endif

#ifdef CCMATH_HAS_SIMD_SSE2
	#include "simd/sse2.hpp"
#endif

#include <type_traits>

namespace ccm::_internal::simd
{
	struct NoScalarIntrinsics
	{
		static constexpr bool has_fma				  = false;
		static constexpr bool has_native_rounding	  = false;
		static constexpr bool available				  = false;
		static constexpr bool use_rounding_intrinsics = false;
	};

	template <typename VectorOps, typename ScalarOps = NoScalarIntrinsics>
	struct Backend
	{
		using pack_type = Pack<VectorOps>;
		using math_type = ScalarOps;
	};

	template <typename T>
	struct NativeBackend : Backend<Scalar<T>>
	{};

#ifdef CCMATH_HAS_SIMD_SSE2
	template <>
	struct NativeBackend<float> : Backend<Sse2<float>, Sse2Math<float>>
	{};

	template <>
	struct NativeBackend<double> : Backend<Sse2<double>, Sse2Math<double>>
	{};
#endif

#ifdef CCMATH_HAS_SIMD_NEON64
	template <>
	struct NativeBackend<float> : Backend<Neon<float>, NeonMath<float>>
	{};

	template <>
	struct NativeBackend<double> : Backend<Neon<double>, NeonMath<double>>
	{};
#endif

	template <typename T>
	using NativePack = typename NativeBackend<T>::pack_type;
} // namespace ccm::_internal::simd

namespace ccm::_internal::rt
{
	template <typename T>
	using simd_value_t = std::conditional_t<support::fp::get_fp_type<T>() == support::fp::FPType::eBinary64, double, T>;

	template <typename T>
	[[nodiscard]] constexpr simd_value_t<T> simd_input(T value) noexcept
	{
		return static_cast<simd_value_t<T>>(value);
	}

	template <typename T>
	using SimdMath = typename simd::NativeBackend<simd_value_t<T>>::math_type;
} // namespace ccm::_internal::rt
