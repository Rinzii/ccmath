#pragma once

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace ccm::bench
{
	template <typename Row>
	std::string reported_name(const Row & row)
	{
		return row.name + "/real_time";
	}

	template <typename Rows, typename Register>
	void register_in_campaign_order(const Rows & rows, Register register_row)
	{
		const char * path = std::getenv("CCMATH_BENCHMARK_ORDER");
		if (path == nullptr)
		{
			for (const auto & row : rows)
			{
				register_row(row);
			}

			return;
		}

		std::ifstream order(path);
		if (!order)
		{
			throw std::runtime_error("Could not open benchmark order");
		}

		std::vector<typename Rows::const_iterator> scheduled;
		std::set<std::string> names;
		std::string name;

		while (std::getline(order, name))
		{
			const auto row = std::find_if(rows.begin(),
										  rows.end(),
										  [&](const auto & candidate)
										  {
											  return reported_name(candidate) == name;
										  });
			if (row == rows.end())
			{
				throw std::runtime_error("Unknown benchmark in order: " + name);
			}

			if (!names.insert(name).second)
			{
				throw std::runtime_error("Duplicate benchmark in order: " + name);
			}

			scheduled.push_back(row);
		}

		if (!order.eof() || scheduled.empty())
		{
			throw std::runtime_error("Empty or unreadable benchmark order");
		}

		for (const auto row : scheduled)
		{
			register_row(*row);
		}
	}
} // namespace ccm::bench
