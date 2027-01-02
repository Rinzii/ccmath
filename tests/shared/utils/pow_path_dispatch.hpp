#pragma once

#include "ccmath/ccmath.hpp"
#include "ccmath/math/power/__pow/kernel.hpp"
#include "utils/campaign_metadata.hpp"
#include "utils/test_runtime.hpp"

#include <cmath>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>

namespace ccm::test::pow_path
{
	enum class validation_path
	{
		public_default,
		generic_runtime,
		generic_modeled_domain,
	};

	inline std::string path_name(validation_path path)
	{
		switch (path)
		{
		case validation_path::public_default		: return "public_default";
		case validation_path::generic_runtime		: return "generic_runtime";
		case validation_path::generic_modeled_domain: return "generic_modeled_domain";
		}
		return "unknown";
	}

	inline std::optional<validation_path> parse_path(std::string_view raw)
	{
		if (raw == "public" || raw == "public_default")
		{
			return validation_path::public_default;
		}

		if (raw == "generic" || raw == "generic_runtime")
		{
			return validation_path::generic_runtime;
		}

		if (raw == "generic_modeled_domain")
		{
			return validation_path::generic_modeled_domain;
		}

		return std::nullopt;
	}

	struct path_support
	{
		bool supported = false;
		std::string skip_reason;
	};

	template <typename T>
	inline path_support path_is_supported(validation_path path)
	{
		switch (path)
		{
		case validation_path::public_default:
		case validation_path::generic_runtime:
		case validation_path::generic_modeled_domain: return {true, {}};
		}
		return {false, "unknown path"};
	}

	template <typename T>
	inline T invoke(validation_path path, T base, T exponent)
	{
		switch (path)
		{
		case validation_path::public_default:
			if constexpr (std::is_same_v<T, float>)
			{
				return ccm::powf(ccm::test::runtime_value(base), ccm::test::runtime_value(exponent));
			}
			else if constexpr (std::is_same_v<T, double>)
			{
				return ccm::pow(ccm::test::runtime_value(base), ccm::test::runtime_value(exponent));
			}
			else
			{
				return ccm::powl(ccm::test::runtime_value(base), ccm::test::runtime_value(exponent));
			}
		case validation_path::generic_runtime:
		case validation_path::generic_modeled_domain: return ccm::_internal::gen::pow_gen(ccm::test::runtime_value(base), ccm::test::runtime_value(exponent));
		}
		return ccm::_internal::gen::pow_gen(ccm::test::runtime_value(base), ccm::test::runtime_value(exponent));
	}

	struct configuration_report
	{
		std::string configuration_name;
		std::string path;
		std::string compiler;
		std::string platform;
		std::string optimization_mode;
		std::string fma_enabled;
		std::string implementation;
		std::string simd_available;
	};

	template <typename T>
	inline configuration_report make_configuration_report(validation_path path)
	{
		return configuration_report{
			ccm::test::pow_configuration_name(),
			path_name(path),
			ccm::test::compiler_id(),
			ccm::test::platform_id(),
			ccm::test::optimization_mode(),
			ccm::test::fma_status(),
			ccm::test::pow_implementation_name<T>(),
			ccm::test::simd_status(),
		};
	}

	inline std::string configuration_report_json(const configuration_report & report)
	{
		std::ostringstream oss;
		oss << "{"
			<< "\"configuration_name\": \"" << report.configuration_name << "\","
			<< "\"path\": \"" << report.path << "\","
			<< "\"compiler\": \"" << report.compiler << "\","
			<< "\"platform\": \"" << report.platform << "\","
			<< "\"optimization_mode\": \"" << report.optimization_mode << "\","
			<< "\"fma_enabled\": \"" << report.fma_enabled << "\","
			<< "\"implementation\": \"" << report.implementation << "\","
			<< "\"simd_available\": \"" << report.simd_available << "\""
			<< "}";
		return oss.str();
	}

	inline void print_configuration_banner(const configuration_report & report)
	{
		std::cout << "pow validation configuration: " << configuration_report_json(report) << '\n';
	}

} // namespace ccm::test::pow_path
