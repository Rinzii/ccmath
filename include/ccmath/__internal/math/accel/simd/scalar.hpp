#pragma once

#include "../../../config/abi.hpp"
#include "../../../cpp/cstdint.hpp"
#include "../../../support/fp/fp_bits.hpp"

CCM_BEGIN_INTERNAL_NAMESPACE

	namespace simd
	{
		template <typename T>
		struct Scalar
		{
			using value_type  = T;
			using vector_type = T;
			using mask_type	  = bool;

			static constexpr cpp::size_t lanes{1};
			static constexpr bool has_fma{false};

			[[nodiscard]] static T load(const T * values) noexcept
			{
				return *values;
			}

			static void store(T * values, T x) noexcept
			{
				*values = x;
			}

			[[nodiscard]] static T splat(T x) noexcept
			{
				return x;
			}

			[[nodiscard]] static T first(T x) noexcept
			{
				return x;
			}

			[[nodiscard]] static T add(T x, T y) noexcept
			{
				return x + y;
			}

			[[nodiscard]] static T sub(T x, T y) noexcept
			{
				return x - y;
			}

			[[nodiscard]] static T mul(T x, T y) noexcept
			{
				return x * y;
			}

			[[nodiscard]] static T div(T x, T y) noexcept
			{
				return x / y;
			}

			[[nodiscard]] static bool less(T x, T y) noexcept
			{
				return x < y;
			}

			[[nodiscard]] static T select(bool mask, T yes, T no) noexcept
			{
				return mask ? yes : no;
			}

			[[nodiscard]] static T abs(T x) noexcept
			{
				return support::fp::FPBits<T>::abs_value(x);
			}
		};
	} // namespace simd

CCM_END_INTERNAL_NAMESPACE
