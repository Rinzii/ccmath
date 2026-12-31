/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

namespace
{
	std::filesystem::path repo_root()
	{
		auto current = std::filesystem::path(__FILE__).parent_path();

		while (!current.empty() && current != current.root_path())
		{
			if (std::filesystem::exists(current / "include" / "ccmath"))
			{
				return current;
			}

			current = current.parent_path();
		}

		return std::filesystem::path(__FILE__).parent_path();
	}

	bool is_library_source_file(const std::filesystem::path & path)
	{
		const std::string ext = path.extension().string();
		return ext == ".hpp" || ext == ".h" || ext == ".ipp" || ext == ".inl" || ext == ".inc" || ext == ".hxx" || ext == ".hh";
	}

	bool includes_math_header(std::string_view line)
	{
		auto consume = [&](std::string_view token)
		{
			const auto pos = line.find_first_not_of(" \t");
			if (pos == std::string_view::npos || line.substr(pos, token.size()) != token)
			{
				return false;
			}

			line.remove_prefix(pos + token.size());
			return true;
		};

		if (!consume("#") || !consume("include"))
		{
			return false;
		}

		consume("_next");
		if (!consume("<") && !consume("\""))
		{
			return false;
		}

		line = line.substr(0, line.find_first_of(">\""));
		if (const auto pos = line.find_last_of("/\\"); pos != std::string_view::npos)
		{
			line.remove_prefix(pos + 1);
		}

		return line == "cmath" || line == "math.h" || line == "ctgmath" || line == "tgmath.h" || line == "corecrt_math.h" || line == "corecrt_math_defines.h";
	}
} // namespace

TEST(CcmathImplementationPolicyTests, RecognizesCMathIncludes)
{
	EXPECT_TRUE(includes_math_header(" # include <cmath>"));
	EXPECT_TRUE(includes_math_header("#include<math.h>"));
	EXPECT_TRUE(includes_math_header("#include \"corecrt_math.h\""));
	EXPECT_TRUE(includes_math_header("#include_next <ucrt/corecrt_math_defines.h>"));
	EXPECT_FALSE(includes_math_header("#include <ccmath/ccmath.hpp>"));
	EXPECT_FALSE(includes_math_header("// #include <math.h>"));
}

TEST(CcmathImplementationPolicyTests, LibraryHeadersDoNotIncludeCmath)
{
	const std::filesystem::path include_root = repo_root() / "include" / "ccmath";

	std::vector<std::string> violations;

	for (const auto & entry : std::filesystem::recursive_directory_iterator(include_root))
	{
		if (!entry.is_regular_file())
		{
			continue;
		}

		if (!is_library_source_file(entry.path()))
		{
			continue;
		}

		std::ifstream input(entry.path());
		ASSERT_TRUE(input.is_open()) << "failed to open " << entry.path().string();

		std::string line;
		int line_number = 0;

		while (std::getline(input, line))
		{
			++line_number;
			if (includes_math_header(line))
			{
				violations.push_back(entry.path().string() + ":" + std::to_string(line_number));
			}
		}
	}

	EXPECT_TRUE(violations.empty());
	if (!violations.empty())
	{
		for (const std::string & violation : violations)
		{
			ADD_FAILURE() << "forbidden platform math include in library header: " << violation;
		}
	}
}
