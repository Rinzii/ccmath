// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include <cstddef>
#ifdef CCMATH_COMPARE_NATIVE
	#define SIDE native
#else
	#define SIDE independent
#endif
namespace SIDE
{
	template <class T>
	void roots(T *, const T *, std::size_t);
	template <class T>
	void residues(T *, const T *, const T *, std::size_t);
} // namespace SIDE

extern "C" __declspec(dllexport) void roots_f(float * out, const float * x, std::size_t count)
{
	SIDE::roots(out, x, count);
}

extern "C" __declspec(dllexport) void roots_d(double * out, const double * x, std::size_t count)
{
	SIDE::roots(out, x, count);
}

extern "C" __declspec(dllexport) void residues_f(float * out, const float * x, const float * y, std::size_t count)
{
	SIDE::residues(out, x, y, count);
}

extern "C" __declspec(dllexport) void residues_d(double * out, const double * x, const double * y, std::size_t count)
{
	SIDE::residues(out, x, y, count);
}
