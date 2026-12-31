#include "accuracy/unary_mpfr_runner.hpp"

#include <ccmath/math/power/sqrt.hpp>
#include <ccmath/math/trig/sin.hpp>

#if defined(CCMATH_SHOWCASE_HAS_GCEM)
	#include <gcem.hpp>
#endif

#include <iostream>
#include <optional>
#include <string>
#include <string_view>

namespace
{
	std::optional<std::string> option_value(int argc, char ** argv, std::string_view prefix)
	{
		for (int i = 1; i < argc; ++i)
		{
			const std::string_view arg = argv[i];
			if (arg.rfind(prefix, 0) == 0)
			{
				return std::string(arg.substr(prefix.size()));
			}
		}

		return std::nullopt;
	}
} // namespace

int main(int argc, char ** argv)
{
	const auto function = option_value(argc, argv, "--function=").value_or("");
	const auto path		= option_value(argc, argv, "--path=").value_or("all");
	const auto backend	= option_value(argc, argv, "--backend=").value_or("all");
	const auto output	= option_value(argc, argv, "--log-output=");
	if ((function != "sqrt" && function != "sin") || (path != "all" && path != "public" && path != "public_default") ||
		(backend != "all" && backend != "ccmath" && backend != "gcem"))
	{
		std::cerr << "usage: showcase_accuracy --function=sqrt|sin [--backend=all|ccmath|gcem] [--log-output=path.json]\n";
		return 2;
	}

	int status = 0;
	if (backend != "gcem")
	{
		status |= ccm::showcase::accuracy::run(function, "ccmath", function == "sqrt" ? +[](double x){ return ccm::sqrt(x); } : +[](double x){ return ccm::sin(x); }, output);
	}
#if defined(CCMATH_SHOWCASE_HAS_GCEM)
	if (backend != "ccmath")
	{
		status |= ccm::showcase::accuracy::run(function, "gcem", function == "sqrt" ? +[](double x){ return gcem::sqrt(x); } : +[](double x){ return gcem::sin(x); }, output);
	}
#else
	if (backend == "gcem")
	{
		std::cerr << "GCEM comparison disabled in this build\n";
		return 2;
	}
#endif
	return status;
}
