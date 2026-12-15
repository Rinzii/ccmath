#pragma once

#include <cfenv>

namespace ccm::test
{
	inline bool TrySetRoundingMode(int rounding_mode)
	{
		if (std::fesetround(rounding_mode) != 0)
		{
			return false;
		}

		return std::fegetround() == rounding_mode;
	}

	class ScopedRoundingMode
	{
	public:
		explicit ScopedRoundingMode(int rounding_mode) : saved_(std::fegetround()), active_(TrySetRoundingMode(rounding_mode)) {}

		ScopedRoundingMode(const ScopedRoundingMode &)			   = delete;
		ScopedRoundingMode & operator=(const ScopedRoundingMode &) = delete;

		~ScopedRoundingMode()
		{
			if (active_)
			{
				std::fesetround(saved_);
			}
		}

		[[nodiscard]] bool active() const
		{
			return active_;
		}

	private:
		int saved_;
		bool active_;
	};
} // namespace ccm::test
