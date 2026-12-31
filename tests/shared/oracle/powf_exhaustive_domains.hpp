#pragma once

#include "oracle_campaign_common.hpp"

#include <cmath>
#include <cstdint> // IWYU pragma: keep

namespace ccm::test::oracle::powf_domains
{
	inline std::uint32_t mantissa_step(campaign_mode mode)
	{
		return mode == campaign_mode::quick ? (1u << 15) : (mode == campaign_mode::extended ? (1u << 8) : 1u);
	}

	template <typename AddCaseFn>
	void add_mantissa_sweep(campaign_mode mode, AddCaseFn add_case)
	{
		const auto step = mantissa_step(mode);

		for (float exponent : {2.0F, 0.5F, -1.0F, 3.14159265F})
		{
			for (std::uint32_t mantissa = 0; mantissa < (1u << 23); mantissa += step)
			{
				add_case(ccm::_internal::support::bit_cast<float>(0x3f800000u | mantissa), exponent, "reduced-domain exhaustive [1,2) mantissa sweep");
			}
		}
	}

	template <typename AddCaseFn>
	void add_all_x_for_y(campaign_mode mode, AddCaseFn add_case)
	{
		const std::uint32_t step = (mode == campaign_mode::quick) ? (1u << 20) : (mode == campaign_mode::extended ? (1u << 12) : (1u << 8));

		for (float exponent : {2.0F, -1.0F, 0.5F})
		{
			for (std::uint32_t bits = 0; bits < 0x7f800000u; bits += step)
			{
				add_case(ccm::_internal::support::bit_cast<float>(bits), exponent, "all-x-for-selected-y");
			}
		}
	}

	template <typename AddCaseFn>
	void add_all_y_for_x(campaign_mode mode, AddCaseFn add_case)
	{
		const std::uint32_t step = (mode == campaign_mode::quick) ? (1u << 20) : (mode == campaign_mode::extended ? (1u << 12) : (1u << 8));

		for (float base : {1.25F, 2.0F, 0.5F, -2.0F})
		{
			for (std::uint32_t bits = 0; bits < 0x7f800000u; bits += step)
			{
				add_case(base, ccm::_internal::support::bit_cast<float>(bits), "all-y-for-selected-x");
			}
		}
	}

	template <typename AddCaseFn>
	void add_exponent_field_sweep(campaign_mode mode, AddCaseFn add_case)
	{
		for (const float base : {1.0F, -1.0F, 2.0F, -2.0F, 0x1.0p-126F, 0x1.0p-149F})
		{
			for (const std::uint32_t raw_exponent : {0x00000000u, 0x3f800000u, 0x40000000u, 0x40400000u, 0xbf800000u})
			{
				add_case(base, ccm::_internal::support::bit_cast<float>(raw_exponent), "selected-x sweep across exact exponent anchors");
			}
		}

		if (mode == campaign_mode::release)
		{
			for (std::uint32_t exp_field = 0; exp_field < 256u; ++exp_field)
			{
				const std::uint32_t raw = (exp_field << 23) | 0x400000u;
				add_case(1.25F, ccm::_internal::support::bit_cast<float>(raw), "mantissa-fixed exponent-field sweep");
			}
		}
	}

	template <typename AddCaseFn>
	void add_subnormal_x(campaign_mode mode, AddCaseFn add_case)
	{
		const auto step = mantissa_step(mode);

		for (std::uint32_t bits = 1; bits < 0x00800000u; bits += step)
		{
			add_case(ccm::_internal::support::bit_cast<float>(bits), 2.0F, "subnormal-base sweep");
			add_case(ccm::_internal::support::bit_cast<float>(bits | 0x80000000u), 2.0F, "negative subnormal-base sweep");
		}
	}

	template <typename AddCaseFn>
	void add_unit_interval(campaign_mode mode, AddCaseFn add_case)
	{
		const auto step = mantissa_step(mode);

		for (float exponent : {2.0F, 0.5F, -1.0F, 3.14159265F})
		{
			for (std::uint32_t i = 0; i <= (1u << 23); i += step)
			{
				add_case(static_cast<float>(i) * 0x1p-23F, exponent, "unit-interval sweep");
			}
		}
	}

	template <typename AddCaseFn>
	void add_negative_base(campaign_mode, AddCaseFn add_case)
	{
		for (float exponent : {-3.0F, -2.0F, -1.0F, 1.0F, 2.0F, 3.0F, 8388607.0F, 8388608.0F, 8388609.0F, 16777216.0F})
		{
			add_case(-1.0F, exponent, "integer-parity threshold campaign");
		}

		for (float exponent : {0.5F, 1.5F, 3.5F, std::nextafter(1.0F, 2.0F)})
		{
			add_case(-2.0F, exponent, "negative-base non-integer boundary campaign");
		}
	}

	template <typename AddCaseFn>
	void add_overflow_threshold(campaign_mode, AddCaseFn add_case)
	{
		for (float exponent : {126.0F, 127.0F, 128.0F, 129.0F})
		{
			add_case(2.0F, exponent, "overflow-threshold campaign");
		}
	}

	template <typename AddCaseFn>
	void add_underflow_threshold(campaign_mode, AddCaseFn add_case)
	{
		for (float exponent : {-150.0F, -151.0F, -152.0F})
		{
			add_case(2.0F, exponent, "underflow-threshold campaign");
		}
	}
} // namespace ccm::test::oracle::powf_domains
