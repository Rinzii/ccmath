// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#ifdef CCMATH_COMPARE_NATIVE
	#include <cmath>
namespace math = std;
	#define SIDE native
#else
	#include <ccmath/math/basic/fmod.hpp>
	#include <ccmath/math/power/sqrt.hpp>
namespace math = ccm;
	#define SIDE independent
#endif
#include <cstddef>

namespace SIDE
{
	template <class T>
	void roots(T * out, const T * x, std::size_t n)
	{
		for (std::size_t i = 0; i < n; ++i)
		{
			out[i] = math::sqrt(x[i]);
		}
	}

	template <class T>
	void residues(T * out, const T * x, const T * y, std::size_t n)
	{
		for (std::size_t i = 0; i < n; ++i)
		{
			out[i] = math::fmod(x[i], y[i]);
		}
	}

	template void roots(float *, const float *, std::size_t);
	template void roots(double *, const double *, std::size_t);
	template void residues(float *, const float *, const float *, std::size_t);
	template void residues(double *, const double *, const double *, std::size_t);

#ifndef CCMATH_COMPARE_NATIVE
	// Discarding the result must preserve error reporting even if the compiler eliminates the arithmetic.
	template <class T>
	void discard_root(const T * x)
	{
		if (x)
		{
			math::sqrt(*x); // NOLINT(bugprone-unused-return-value)
		}
		else
		{
			math::sqrt(T{-1}); // NOLINT(bugprone-unused-return-value)
		}
	}

	template void discard_root(const float *);
	template void discard_root(const double *);

	template <class T>
	void discard_residue(const T * x)
	{
		if (x)
		{
			math::fmod(*x, T{1}); // NOLINT(bugprone-unused-return-value)
		}
		else
		{
			math::fmod(T{1}, T{0}); // NOLINT(bugprone-unused-return-value)
		}
	}

	template void discard_residue(const float *);
	template void discard_residue(const double *);
#endif
} // namespace SIDE
