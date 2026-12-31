// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#include "mpfr_scalar.hpp"

#include <ccmath/__internal/predef/inline_asm.hpp>
#include <ccmath/__internal/support/fenv/fenv_support.hpp>

#include <array>
#include <cerrno>
#include <cfenv>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <random>
#include <type_traits>

#if defined(__SSE2__) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2) || (defined(_M_X64) && !defined(_M_ARM64EC))
	#include <immintrin.h>
	#define CCM_TEST_ROOT_TRAPS 1
#elif defined(__linux__) && defined(__aarch64__) && defined(CCM_INLINE_ASM)
	#define CCM_TEST_ROOT_FZ 1
#endif

namespace independent
{
	template <typename T>
	void packed_roots(T *, const T *, std::size_t);
}

namespace
{
#ifdef CCM_TEST_ROOT_FZ
	std::uint64_t read_control()
	{
		std::uint64_t word;
		CCM_INLINE_ASM("mrs %0, fpcr" : "=r"(word));
		return word;
	}

	void write_control(std::uint64_t word)
	{
		CCM_INLINE_ASM("msr fpcr, %0" : : "r"(word) : "memory");
	}
#endif
	using namespace ccm::test::oracle;
	namespace fenv			  = ccm::_internal::support::fenv;
	constexpr bool exceptions = (fenv::ccm_math_err_handling() & fenv::get_mode(fenv::ccm_math_err_mode::eErrnoExcept)) != 0;
	constexpr bool errors	  = (fenv::ccm_math_err_handling() & fenv::get_mode(fenv::ccm_math_err_mode::eErrno)) != 0;
	constexpr int flags		  = FE_DIVBYZERO | FE_OVERFLOW | FE_UNDERFLOW | FE_INEXACT | FE_INVALID;

	// A speculative signaling comparison would raise invalid even though the operations are exact.
	template <class T>
	bool trap_masks()
	{
#ifdef CCM_TEST_ROOT_TRAPS
		using L = std::numeric_limits<T>;
		std::array<T, 129> x{};
		x.fill(T(16));
		x[1]			   = -T(0);
		x[64]			   = L::quiet_NaN();
		const auto saved   = _mm_getcsr();
		const auto control = saved & ~static_cast<unsigned>(_MM_EXCEPT_MASK | _MM_MASK_INVALID | _MM_MASK_INEXACT);
		_mm_setcsr(control);
		independent::packed_roots(x.data(), x.data(), x.size());
		const auto result = _mm_getcsr();
		_mm_setcsr(saved);
		if (result != control || !std::signbit(x[1]) || !std::isnan(x[64]))
		{
			return false;
		}

		for (std::size_t k = 0; k < x.size(); ++k)
		{
			if (k != 1 && k != 64 && x[k] != T(4))
			{
				return false;
			}
		}
#endif
		return true;
	}

	template <class T>
	bool run()
	{
		using L						   = std::numeric_limits<T>;
		using U						   = std::conditional_t<sizeof(T) == 4, std::uint32_t, std::uint64_t>;
		constexpr U sign			   = U(1) << (8 * sizeof(U) - 1);
		constexpr U inf				   = sign - (U(1) << (L::digits - 1));
		constexpr U quiet			   = U(1) << (L::digits - 2);
		constexpr std::size_t capacity = 1024;
		std::mt19937_64 rng(739);
		mpfr_scratch<1> ref;
		ref.ensure(L::digits);

		std::array<U, capacity> words{}, expected{};
		alignas(32) std::array<T, capacity + 16> input{}, output{};
		std::size_t total = 0, wrong = 0;
		independent::packed_roots<T>(nullptr, nullptr, 0);

		for (int mode : {FE_TONEAREST, FE_UPWARD, FE_TOWARDZERO, FE_DOWNWARD})
		{
			if (std::fesetround(mode) != 0)
			{
				return false;
			}

			const auto rnd	 = fe_to_mpfr_rounding(mode);
			const auto check = [&](std::size_t n, std::size_t offset, int preset, [[maybe_unused]] unsigned control = 0)
			{
				input.fill(T(-37));
				output.fill(T(-37));
				T * src = input.data() + offset;
				std::memcpy(src, words.data(), n * sizeof(T));
				bool domain = false, invalid = false, inexact = false;

				for (std::size_t j = 0; j < n; ++j)
				{
					const U w = words[j], a = w & ~sign;
					if (a > inf)
					{
						invalid |= (w & quiet) == 0;
						expected[j] = w | quiet;
					}
					else if ((w & sign) != 0 && a != 0)
					{
						domain = invalid = true;
#ifdef CCM_CONFIG_DETERMINISTIC
						expected[j] = inf | quiet;
#else
						expected[j] = sign | inf | quiet;
#endif
					}
					else
					{
						mpfr_set_scalar(ref.in[0], src[j]);
						inexact |= mpfr_sqrt(ref.out, ref.in[0], rnd) != 0;
						const T r = mpfr_get_scalar<T>(ref.out, rnd);
						std::memcpy(&expected[j], &r, sizeof(r));
					}
				}

				for (bool inplace : {false, true})
				{
					auto & buffer = inplace ? input : output;
					T * dst		  = buffer.data() + (inplace ? offset : 9 - offset);
					std::feclearexcept(FE_ALL_EXCEPT);
					if (preset)
					{
						std::feraiseexcept(preset);
					}

					const int before = std::fetestexcept(flags);
					errno			 = EILSEQ;

					// Only the consumer runs with DAZ and FTZ. MPFR needs gradual underflow.
#if defined(CCM_TEST_ROOT_TRAPS)
					const auto saved = _mm_getcsr();
					if (control)
					{
						_mm_setcsr(saved | control);
					}
#elif defined(CCM_TEST_ROOT_FZ)
					const auto saved = read_control();
					if (control)
					{
						write_control(saved | control);
					}
#endif
					independent::packed_roots(dst, src, n);
					const int error	 = errno;
					const int raised = std::fetestexcept(flags);
#ifdef CCM_TEST_ROOT_TRAPS
					const auto changed = (_mm_getcsr() ^ (saved | control)) & ~static_cast<unsigned>(_MM_EXCEPT_MASK);
					if (control)
					{
						_mm_setcsr(saved);
					}

					if (changed)
					{
						++wrong;
					}
#elif defined(CCM_TEST_ROOT_FZ)
					const auto changed = read_control() ^ (saved | control);
					if (control)
					{
						write_control(saved);
					}

					if (changed)
					{
						++wrong;
					}
#endif
					const int want = before | ((exceptions && invalid) ? FE_INVALID : 0) | ((exceptions && inexact) ? FE_INEXACT : 0);

					// Hardware sqrt can set FE_INEXACT even with explicit reporting disabled.
					const int allowed = want | (inexact ? FE_INEXACT : 0);
					if ((raised & want) != want || (raised & ~allowed) || error != (errors && domain ? EDOM : EILSEQ) || std::fegetround() != mode ||
						dst[-1] != T(-37) || dst[n] != T(-37) || (!inplace && std::memcmp(src, words.data(), sizeof(T) * n)))
					{
						if (++wrong <= 6)
						{
							std::fprintf(stderr,
										 "p%d mode%x n%zu offset%zu inplace%d flags%x/%x errno%d domain%d\n",
										 L::digits,
										 mode,
										 n,
										 offset,
										 int(inplace),
										 raised,
										 want,
										 error,
										 int(domain));
						}
					}

					for (std::size_t j = 0; j < n; ++j)
					{
						U got{};
						std::memcpy(&got, dst + j, sizeof(T));
						if (got != expected[j])
						{
							if (++wrong <= 6)
							{
								std::fprintf(stderr,
											 "p%d mode%x n%zu lane%zu input%llx got%llx expected%llx\n",
											 L::digits,
											 mode,
											 n,
											 j,
											 static_cast<unsigned long long>(words[j]),
											 static_cast<unsigned long long>(got),
											 static_cast<unsigned long long>(expected[j]));
							}
						}
					}

					total += n;
				}
			};

			constexpr U one		 = inf / 2 - quiet;
			constexpr U single[] = {0,
									sign,
									inf,
									inf | sign,
									inf | quiet | 5,
									inf | 1,
									inf | sign | quiet | 3,
									inf | sign | 7,
									one | sign,
									sign | 1,
									1,
									quiet * 2 - 1,
									quiet * 2,
									inf - 1,
									one - 1,
									one + 1};
			words.fill(one);

			for (std::size_t n = 0; n <= 65; ++n)
			{
				if (n > 25 && (n < 31 || (n > 33 && n < 63)))
				{
					continue;
				}

				check(n, 1 + n % 8, FE_DIVBYZERO);

				for (std::size_t j = 0; j < n; ++j)
				{
					for (const auto w : single)
					{
						words[j] = w;
						check(n, 1 + j % 8, (j % 2) ? FE_DIVBYZERO : 0);
					}

					words[j] = one;
				}
			}

			for (std::size_t block = 0; block < 144; ++block)
			{
				for (auto & w : words)
				{
					w = U(rng());
					if (block < 40)
					{
						w &= ~sign;
					}
					else if (block < 64)
					{
						w &= 2 * quiet - 1;
					}
					else if (block < 96)
					{
						w = (w & (2 * quiet - 1)) | one;
					}
					else if (block < 112)
					{
						w = (w & (2 * quiet - 1)) | (inf - 2 * quiet);
					}
				}

				check(capacity - block % 9, 1 + block % 8, block % 3 ? 0 : FE_INEXACT);
			}
#if defined(CCM_TEST_ROOT_TRAPS) && (defined(_M_X64) || defined(__x86_64__))
			// FXSAVE records the writable MXCSR mask at byte offset 28.
			alignas(16) unsigned char state[512]{};
			_fxsave(state);
			if (state[28] & 0x40)
			{
				for (auto & w : words)
				{
					w = U(rng()) & (quiet * 2 - 1);
				}

				for (auto mask : {0x40u, 0x8040u})
				{
					check(133, 2, FE_DIVBYZERO, mask);
					check(63, 5, 0, mask);
					check(1, 1, 0, mask);
				}

				for (std::size_t j = 0; j < sizeof(single) / sizeof(*single); ++j)
				{
					words[j * 7] = single[j];
				}

				check(129, 3, 0, 0x8040u); // DAZ and FTZ enabled.
			}
#elif defined(CCM_TEST_ROOT_FZ)
			constexpr unsigned flush = 1U << 24;

			for (auto & w : words)
			{
				w = U(rng()) & (quiet * 2 - 1);
			}
			check(133, 2, FE_DIVBYZERO, flush);
			check(63, 5, 0, flush);
			check(1, 1, 0, flush);

			for (std::size_t j = 0; j < sizeof(single) / sizeof(*single); ++j)
			{
				words[j * 7] = single[j];
			}
			check(129, 3, 0, flush);
#endif
		}

		std::printf("packed sqrt p%d evaluations=%zu wrong=%zu\n", L::digits, total, wrong);
		return std::fesetround(FE_TONEAREST) == 0 && wrong == 0 && trap_masks<T>();
	}
} // namespace

int main()
{
	const bool f = run<float>(), d = run<double>();
	return f && d ? 0 : 1;
}
