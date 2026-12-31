#include "batch.hpp"

#include <cstring>
#include <type_traits>

using FloatVector  = float __attribute__((vector_size(CCM_POW_BYTES)));
using DoubleVector = double __attribute__((vector_size(CCM_POW_BYTES)));

extern "C" FloatVector CCM_POW_FLOAT_SYMBOL(FloatVector, FloatVector);
extern "C" DoubleVector CCM_POW_DOUBLE_SYMBOL(DoubleVector, DoubleVector);

namespace ccm::bench::power::CCM_POW_NAMESPACE
{
	template <typename T, int Power>
	void batch(const T * __restrict bases, const T * __restrict exponents, T * __restrict output, std::size_t count)
	{
		using Vector				= std::conditional_t<std::is_same_v<T, float>, FloatVector, DoubleVector>;
		constexpr std::size_t lanes = sizeof(Vector) / sizeof(T);
		const auto evaluate			= [](Vector x, Vector y)
		{
			if constexpr (std::is_same_v<T, float>)
			{
				return CCM_POW_FLOAT_SYMBOL(x, y);
			}
			else
			{
				return CCM_POW_DOUBLE_SYMBOL(x, y);
			}
		};

		std::size_t i = 0;

		for (; count - i >= lanes; i += lanes)
		{
			Vector x{};
			std::memcpy(&x, bases + i, sizeof(x));
			Vector y = Vector{} + static_cast<T>(Power);
			if constexpr (Power == 0)
			{
				std::memcpy(&y, exponents + i, sizeof(y));
			}

			const Vector z = evaluate(x, y);
			std::memcpy(output + i, &z, sizeof(z));
		}

		if (i < count)
		{
			const std::size_t bytes = (count - i) * sizeof(T);
			Vector x				= Vector{} + static_cast<T>(1);
			std::memcpy(&x, bases + i, bytes);
			Vector y = Vector{} + static_cast<T>(Power);
			if constexpr (Power == 0)
			{
				std::memcpy(&y, exponents + i, bytes);
			}

			const Vector z = evaluate(x, y);
			std::memcpy(output + i, &z, bytes);
		}
	}
} // namespace ccm::bench::power::CCM_POW_NAMESPACE

#include "batch_table.hpp"
