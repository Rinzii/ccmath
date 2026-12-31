// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <xmmintrin.h>

#include <ccmath/ext/batch.hpp>
#include <ccmath/math/basic/fmod.hpp>
#include <ccmath/math/power/sqrt.hpp>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <type_traits>

namespace
{
	constexpr int count		= 129;
	constexpr int first_bad = 13;

	enum class Operation
	{
		root,
		mod,
		discard_root,
		discard_mod,
		roots,
		mods,
		remainders,
		quotients
	};

	template <class T>
	__declspec(noinline) void calculate(T * out, const T * x, const T * y, Operation op)
	{
		int q[count]{};
		switch (op)
		{
		case Operation::root: out[0] = ccm::sqrt(x[first_bad]); break;
		case Operation::mod : out[0] = ccm::fmod(x[first_bad], y[first_bad]); break;
		case Operation::discard_root:
			ccm::sqrt(x[first_bad]); // NOLINT(bugprone-unused-return-value)
			break;
		case Operation::discard_mod:
			ccm::fmod(x[first_bad], y[first_bad]); // NOLINT(bugprone-unused-return-value)
			break;
		case Operation::roots	  : ccm::ext::batch::sqrt(x, out, count); break;
		case Operation::mods	  : ccm::ext::batch::fmod(x, y, out, count); break;
		case Operation::remainders: ccm::ext::batch::remainder(x, y, out, count); break;
		case Operation::quotients : ccm::ext::batch::remquo(x, y, out, q, count); break;
		}
	}

#if defined(_M_IX86)
	// Win32 can group exceptions together. In MXCSR each mask is seven bits above its flag.
	constexpr bool expected_sse_cause(unsigned csr, bool precision)
	{
		const unsigned cause	= csr & _MM_EXCEPT_MASK & ~(csr >> 7);
		const unsigned expected = precision ? _MM_EXCEPT_INEXACT : _MM_EXCEPT_INVALID;
		return cause == expected;
	}

	static_assert(expected_sse_cause(_MM_EXCEPT_INVALID, false));
	static_assert(expected_sse_cause(_MM_EXCEPT_INEXACT, true));
	static_assert(!expected_sse_cause(_MM_EXCEPT_INVALID, true));
	static_assert(!expected_sse_cause(_MM_EXCEPT_INVALID | _MM_MASK_INVALID, false));
	static_assert(!expected_sse_cause(_MM_EXCEPT_INVALID | _MM_EXCEPT_INEXACT, false));
#endif

	int trap_filter(const EXCEPTION_POINTERS * info, bool precision)
	{
		const auto code = info->ExceptionRecord->ExceptionCode;
		if (code == (precision ? EXCEPTION_FLT_INEXACT_RESULT : EXCEPTION_FLT_INVALID_OPERATION))
		{
			return EXCEPTION_EXECUTE_HANDLER;
		}
#if defined(_M_IX86)
		const auto & context = *info->ContextRecord;
		if ((code == STATUS_FLOAT_MULTIPLE_FAULTS || code == STATUS_FLOAT_MULTIPLE_TRAPS) &&
			(context.ContextFlags & CONTEXT_EXTENDED_REGISTERS) == CONTEXT_EXTENDED_REGISTERS)
		{
			unsigned csr;
			std::memcpy(&csr, context.ExtendedRegisters + offsetof(XSAVE_FORMAT, MxCsr), sizeof(csr));
			if (expected_sse_cause(csr, precision))
			{
				return EXCEPTION_EXECUTE_HANDLER;
			}
		}
#endif
		return EXCEPTION_CONTINUE_SEARCH;
	}

	template <class T>
	__declspec(noinline) bool observe(T * out, const T * x, const T * y, Operation op, bool precision = false)
	{
		const unsigned original = _mm_getcsr();
		bool trapped			= false;
		__try
		{
			_mm_setcsr(original & ~static_cast<unsigned>(_MM_EXCEPT_MASK | (precision ? _MM_MASK_INEXACT : _MM_MASK_INVALID)));
			calculate(out, x, y, op);
		}
		__except (trap_filter(GetExceptionInformation(), precision))
		{
			trapped = true;
		}
		_mm_setcsr(original);
		return trapped;
	}

	template <class T>
	bool check()
	{
		T x[count], y[count], out[count];
		using U = std::conditional_t<sizeof(T) == 4, std::uint32_t, std::uint64_t>;

		// MSVC can quiet a binary32 signaling constant in a floating-point initializer.
		static volatile U source = static_cast<U>(sizeof(T) == 4 ? 0x7f8000a5ULL : 0x7ff00000000000a5ULL);
		bool ok					 = true;

		for (int j = 0; j < 2; ++j)
		{
			for (int test = 0; test <= static_cast<int>(Operation::quotients); ++test)
			{
				const auto op = static_cast<Operation>(test);

				for (int i = 0; i < count; ++i)
				{
					x[i]   = T(4);
					y[i]   = T(3);
					out[i] = T(-7);
				}

				if (j == 0)
				{
					x[first_bad] = T(-1);
					y[first_bad] = T(0);
				}
				else
				{
					const U raw = source;
					std::memcpy(&x[first_bad], &raw, sizeof(raw));
				}

				const bool hit = observe(out, x, y, op);
				bool ordered   = true;
#if defined(CCM_CONFIG_DISABLE_FENV) || defined(CCM_MATH_HAS_NO_EXCEPT)
				constexpr bool expected = false;
#else
				constexpr bool expected = true;
#endif
				if (expected && op >= Operation::roots)
				{
					for (int i = 0; i < count; ++i)
					{
						ordered &= out[i] == (i < first_bad ? (op == Operation::roots ? T(2) : T(1)) : T(-7));
					}
				}

				if (hit != expected || !ordered)
				{
					std::printf("p%d test %d signaling %d caught %d expected %d ordered %d\n",
								std::numeric_limits<T>::digits,
								test,
								j,
								static_cast<int>(hit),
								static_cast<int>(expected),
								static_cast<int>(ordered));
					ok = false;
				}
			}
		}
#if defined(CCMATH_HAS_SCALAR_SSE2)
		// The first inexact square root should trap before we store its value.
		for (int i = 0; i < count; ++i)
		{
			x[i]   = i == first_bad ? T(2) : T(4);
			out[i] = T(-7);
		}
		const bool hit = observe(out, x, y, Operation::roots, true);
		bool ordered   = true;

		for (int i = 0; i < count; ++i)
		{
			ordered &= out[i] == (i < first_bad ? T(2) : T(-7));
		}

		if (!hit || !ordered)
		{
			std::printf("p%d inexact roots caught %d ordered %d\n", std::numeric_limits<T>::digits, static_cast<int>(hit), static_cast<int>(ordered));
			ok = false;
		}
#endif
		return ok;
	}
} // namespace

int main()
{
	const bool single	= check<float>();
	const bool binary64 = check<double>();
	return single && binary64 ? 0 : 1;
}
