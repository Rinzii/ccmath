#pragma once

#include "../../../config/abi.hpp"
#include "../../../cpp/cstdint.hpp"

CCM_BEGIN_INTERNAL_NAMESPACE

	namespace simd
	{
		template <typename VectorOps>
		class Pack
		{
		public:
			using value_type = typename VectorOps::value_type;
			using mask_type	 = typename VectorOps::mask_type;

			static constexpr cpp::size_t lanes = VectorOps::lanes;
			static constexpr bool has_fma	   = VectorOps::has_fma;

			[[nodiscard]] static Pack load(const value_type * values) noexcept
			{
				return Pack{VectorOps::load(values)};
			}

			void store(value_type * values) const noexcept
			{
				VectorOps::store(values, m_value);
			}

			[[nodiscard]] static Pack splat(value_type x) noexcept
			{
				return Pack{VectorOps::splat(x)};
			}

			[[nodiscard]] value_type first() const noexcept
			{
				return VectorOps::first(m_value);
			}

			[[nodiscard]] value_type second() const noexcept
			{
				static_assert(lanes >= 2, "No second lane in a scalar pack");
				return VectorOps::second(m_value);
			}

			[[nodiscard]] friend Pack operator+(Pack x, Pack y) noexcept
			{
				return Pack{VectorOps::add(x.m_value, y.m_value)};
			}

			[[nodiscard]] friend Pack operator-(Pack x, Pack y) noexcept
			{
				return Pack{VectorOps::sub(x.m_value, y.m_value)};
			}

			[[nodiscard]] friend Pack operator*(Pack x, Pack y) noexcept
			{
				return Pack{VectorOps::mul(x.m_value, y.m_value)};
			}

			[[nodiscard]] friend Pack operator/(Pack x, Pack y) noexcept
			{
				return Pack{VectorOps::div(x.m_value, y.m_value)};
			}

			[[nodiscard]] friend mask_type operator<(Pack x, Pack y) noexcept
			{
				return VectorOps::less(x.m_value, y.m_value);
			}

			[[nodiscard]] friend Pack select(mask_type mask, Pack yes, Pack no) noexcept
			{
				return Pack{VectorOps::select(mask, yes.m_value, no.m_value)};
			}

			[[nodiscard]] friend Pack abs(Pack x) noexcept
			{
				return Pack{VectorOps::abs(x.m_value)};
			}

			[[nodiscard]] friend Pack multiply_add(Pack x, Pack y, Pack z) noexcept
			{
				if constexpr (has_fma)
				{
					return Pack{VectorOps::fmadd(x.m_value, y.m_value, z.m_value)};
				}
				else
				{
					return x * y + z;
				}
			}

		private:
			using vector_type = typename VectorOps::vector_type;

			explicit Pack(vector_type value) noexcept : m_value(value) {}

			vector_type m_value;
		};
	} // namespace simd

CCM_END_INTERNAL_NAMESPACE
