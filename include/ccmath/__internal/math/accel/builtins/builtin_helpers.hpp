#pragma once

#include <limits>
#include <type_traits>

/// \cond CCMATH_INTERNAL
namespace ccm::_internal::builtin
{

	template <typename T>
	inline constexpr bool is_valid_builtin_type = std::is_same_v<T, float> || std::is_same_v<T, double> || std::is_same_v<T, long double>;

	template <typename T>
	inline constexpr bool is_valid_comparison_builtin_type =
#ifdef CCM_CONFIG_DISABLE_COMPARISON_BUILTINS
		false;
#else
		is_valid_builtin_type<T>;
#endif

	template <typename T>
	inline constexpr bool is_valid_platform_dependent_builtin_type =
#ifdef CCM_CONFIG_DETERMINISTIC
		false;
#else
		is_valid_builtin_type<T>;
#endif

	template <typename T>
	inline constexpr bool is_valid_transcendental_builtin_type =
#if defined(__APPLE__)
		is_valid_platform_dependent_builtin_type<T> && !(std::is_same_v<T, long double> && std::numeric_limits<T>::digits == 64);
#else
		is_valid_platform_dependent_builtin_type<T>;
#endif

	template <typename T>
	constexpr bool is_finite_argument(T value) noexcept
	{
		if constexpr (std::is_floating_point_v<T>)
		{
			return __builtin_isfinite(value);
		}
		else
		{
			return true;
		}
	}

	/// GCC folds through MPFR and rejects non-finite arguments and results that overflow or underflow.
	template <typename T, typename... Args>
	constexpr bool can_fold(T reference, Args... args) noexcept
	{
		if (!(is_finite_argument(args) && ...) || !__builtin_isfinite(reference))
		{
			return false;
		}

		const T magnitude = reference < T(0) ? -reference : reference;

		return magnitude >= std::numeric_limits<T>::min() * T(2) && magnitude <= std::numeric_limits<T>::max() / T(2);
	}

} // namespace ccm::_internal::builtin

/// \endcond
