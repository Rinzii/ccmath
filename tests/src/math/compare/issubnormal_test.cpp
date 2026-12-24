/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

// The calls are parenthesized because <cmath>, which GoogleTest includes, may define issubnormal as a macro.

#include "ccmath/__internal/predef/attributes/never_inline.hpp"
#include "ccmath/__internal/support/bit_cast.hpp"
#include "ccmath/math/compare/__issubnormal/builtin.hpp"
#include "ccmath/math/compare/__issubnormal/kernel.hpp"
#include "ccmath/math/compare/issubnormal.hpp"
#include "utils/fenv_fixture.hpp"

#include <gtest/gtest.h>

#include <cerrno>
#include <cfenv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <iostream>
#include <limits>
#include <sstream>

namespace
{
	namespace builtin = ccm::_internal::builtin;
	namespace support = ccm::_internal::support;

	template <typename T>
	struct Encoding;

	template <>
	struct Encoding<float>
	{
		using Storage							 = std::uint32_t;
		static constexpr int fraction_length	 = 23;
		static constexpr Storage sign_bit		 = 0x8000'0000U;
		static constexpr Storage max_biased_exp	 = 0xFFU;
		static constexpr Storage fraction_mask	 = 0x007F'FFFFU;
		static constexpr Storage least_subnormal = 0x0000'0001U;
		static constexpr Storage most_subnormal	 = 0x007F'FFFFU;
		static constexpr Storage least_normal	 = 0x0080'0000U;
	};

	template <>
	struct Encoding<double>
	{
		using Storage							 = std::uint64_t;
		static constexpr int fraction_length	 = 52;
		static constexpr Storage sign_bit		 = 0x8000'0000'0000'0000ULL;
		static constexpr Storage max_biased_exp	 = 0x7FFULL;
		static constexpr Storage fraction_mask	 = 0x000F'FFFF'FFFF'FFFFULL;
		static constexpr Storage least_subnormal = 0x0000'0000'0000'0001ULL;
		static constexpr Storage most_subnormal	 = 0x000F'FFFF'FFFF'FFFFULL;
		static constexpr Storage least_normal	 = 0x0010'0000'0000'0000ULL;
	};

	// The hand-written encodings agree with the limits the standard library reports.
	static_assert(support::bit_cast<std::uint32_t>(std::numeric_limits<float>::denorm_min()) == Encoding<float>::least_subnormal);
	static_assert(support::bit_cast<std::uint32_t>(std::numeric_limits<float>::min()) == Encoding<float>::least_normal);
	static_assert(support::bit_cast<std::uint32_t>(std::numeric_limits<float>::infinity()) == 0x7F80'0000U);
	static_assert(support::bit_cast<std::uint64_t>(std::numeric_limits<double>::denorm_min()) == Encoding<double>::least_subnormal);
	static_assert(support::bit_cast<std::uint64_t>(std::numeric_limits<double>::min()) == Encoding<double>::least_normal);
	static_assert(support::bit_cast<std::uint64_t>(std::numeric_limits<double>::infinity()) == 0x7FF0'0000'0000'0000ULL);
	// The greatest subnormal is the encoding just below the least normal.
	static_assert(Encoding<float>::most_subnormal + 1U == Encoding<float>::least_normal);
	static_assert(Encoding<double>::most_subnormal + 1U == Encoding<double>::least_normal);

	// The ways to classify a value. Each test names the path it measures, so a failure says which one broke.
	struct PublicPath
	{
		static constexpr const char * name = "public";

		template <typename T>
		static bool classify(const T & value)
		{
			return (ccm::issubnormal)(value);
		}
	};

	struct KernelPath
	{
		static constexpr const char * name = "kernel";

		template <typename T>
		static bool classify(const T & value)
		{
			return ccm::_internal::gen::issubnormal_gen(value);
		}
	};

	// Usable only where builtin::has_runtime_issubnormal<T> is true. Elsewhere nothing reads its name.
	struct BuiltinPath
	{
		[[maybe_unused]] static constexpr const char * name = "builtin";

		template <typename T>
		static bool classify(const T & value)
		{
			return builtin::issubnormal_rt(value);
		}
	};

	template <typename Storage>
	struct Case
	{
		Storage bits;
		bool subnormal;
	};

	// Each positive encoding is listed with its negation.
	constexpr Case<std::uint32_t> float_cases[] = {
		{0x0000'0000U, false}, // +0
		{0x8000'0000U, false}, // -0
		{0x0000'0001U, true},  // least subnormal, 2^-149
		{0x8000'0001U, true},  //
		{0x0040'0000U, true},  // 2^-127
		{0x8040'0000U, true},  //
		{0x007F'FFFFU, true},  // greatest subnormal, 2^-126 - 2^-149
		{0x807F'FFFFU, true},  //
		{0x0080'0000U, false}, // least normal, 2^-126
		{0x8080'0000U, false}, //
		{0x0080'0001U, false}, // successor of the least normal
		{0x8080'0001U, false}, //
		{0x3F80'0000U, false}, // 1
		{0xBF80'0000U, false}, //
		{0x7F7F'FFFFU, false}, // greatest finite
		{0xFF7F'FFFFU, false}, //
		{0x7F80'0000U, false}, // infinity
		{0xFF80'0000U, false}, //
		{0x7FC0'0000U, false}, // quiet NaN
		{0xFFC0'0000U, false}, //
		{0x7FFF'FFFFU, false}, // quiet NaN, greatest payload
		{0xFFFF'FFFFU, false}, //
		{0x7F80'0001U, false}, // signaling NaN, least payload
		{0xFF80'0001U, false}, //
		{0x7FBF'FFFFU, false}, // signaling NaN, greatest payload
		{0xFFBF'FFFFU, false}, //
	};

	constexpr Case<std::uint64_t> double_cases[] = {
		{0x0000'0000'0000'0000ULL, false}, // +0
		{0x8000'0000'0000'0000ULL, false}, // -0
		{0x0000'0000'0000'0001ULL, true},  // least subnormal, 2^-1074
		{0x8000'0000'0000'0001ULL, true},  //
		{0x0008'0000'0000'0000ULL, true},  // 2^-1023
		{0x8008'0000'0000'0000ULL, true},  //
		{0x000F'FFFF'FFFF'FFFFULL, true},  // greatest subnormal, 2^-1022 - 2^-1074
		{0x800F'FFFF'FFFF'FFFFULL, true},  //
		{0x0010'0000'0000'0000ULL, false}, // least normal, 2^-1022
		{0x8010'0000'0000'0000ULL, false}, //
		{0x0010'0000'0000'0001ULL, false}, // successor of the least normal
		{0x8010'0000'0000'0001ULL, false}, //
		{0x3FF0'0000'0000'0000ULL, false}, // 1
		{0xBFF0'0000'0000'0000ULL, false}, //
		{0x7FEF'FFFF'FFFF'FFFFULL, false}, // greatest finite
		{0xFFEF'FFFF'FFFF'FFFFULL, false}, //
		{0x7FF0'0000'0000'0000ULL, false}, // infinity
		{0xFFF0'0000'0000'0000ULL, false}, //
		{0x7FF8'0000'0000'0000ULL, false}, // quiet NaN
		{0xFFF8'0000'0000'0000ULL, false}, //
		{0x7FFF'FFFF'FFFF'FFFFULL, false}, // quiet NaN, greatest payload
		{0xFFFF'FFFF'FFFF'FFFFULL, false}, //
		{0x7FF0'0000'0000'0001ULL, false}, // signaling NaN, least payload
		{0xFFF0'0000'0000'0001ULL, false}, //
		{0x7FF7'FFFF'FFFF'FFFFULL, false}, // signaling NaN, greatest payload
		{0xFFF7'FFFF'FFFF'FFFFULL, false}, //
	};

	template <typename T, typename Storage, std::size_t N>
	constexpr bool classifies_all(const Case<Storage> (&cases)[N])
	{
		for (const Case<Storage> & test_case : cases)
		{
			const T value = support::bit_cast<T>(test_case.bits);
			if ((ccm::issubnormal)(value) != test_case.subnormal || ccm::_internal::gen::issubnormal_gen(value) != test_case.subnormal)
			{
				return false;
			}
		}
		return true;
	}

	// Compares the constexpr builtin with the portable kernel on every biased exponent, with several fractions and
	// both signs. Where there is no constexpr builtin there is nothing to compare.
	template <typename T>
	constexpr bool constexpr_builtin_matches_kernel()
	{
		if constexpr (builtin::has_constexpr_issubnormal<T>)
		{
			using E					  = Encoding<T>;
			using Storage			  = typename E::Storage;
			const Storage fractions[] = {0, 1, E::fraction_mask};
			for (Storage exponent = 0; exponent <= E::max_biased_exp; ++exponent)
			{
				for (const Storage fraction : fractions)
				{
					for (const Storage sign : {Storage{0}, E::sign_bit})
					{
						const T value = support::bit_cast<T>(static_cast<Storage>(sign | (exponent << E::fraction_length) | fraction));
						if (builtin::issubnormal_ct(value) != ccm::_internal::gen::issubnormal_gen(value))
						{
							return false;
						}
					}
				}
			}
		}
		return true;
	}

	struct WideningCase
	{
		std::uint32_t narrow;
		std::uint64_t wide;
		bool narrow_is_subnormal;
	};

	// Every float subnormal is at least 2^-149, so widening it gives a normal double. The expected encodings show
	// that the widening is exact.
	constexpr WideningCase widening_cases[] = {
		{0x0000'0000U, 0x0000'0000'0000'0000ULL, false}, // +0
		{0x8000'0000U, 0x8000'0000'0000'0000ULL, false}, // -0
		{0x0000'0001U, 0x36A0'0000'0000'0000ULL, true},	 // least subnormal, 2^-149
		{0x8000'0001U, 0xB6A0'0000'0000'0000ULL, true},	 //
		{0x007F'FFFFU, 0x380F'FFFF'C000'0000ULL, true},	 // greatest subnormal, 2^-126 - 2^-149
		{0x807F'FFFFU, 0xB80F'FFFF'C000'0000ULL, true},	 //
		{0x0080'0000U, 0x3810'0000'0000'0000ULL, false}, // least normal, 2^-126
		{0x8080'0000U, 0xB810'0000'0000'0000ULL, false}, //
	};

	constexpr bool widening_is_exact_and_never_subnormal()
	{
		for (const WideningCase & test_case : widening_cases)
		{
			const float narrow = support::bit_cast<float>(test_case.narrow);
			const double wide  = static_cast<double>(narrow);
			if (support::bit_cast<std::uint64_t>(wide) != test_case.wide || (ccm::issubnormal)(narrow) != test_case.narrow_is_subnormal ||
				(ccm::issubnormal)(wide))
			{
				return false;
			}
		}
		return true;
	}

	// Writes an encoding into an existing object. The bits travel as integers and are copied byte for byte, so no
	// floating-point load, store or register touches the value. The volatile read keeps the optimizer from folding
	// the classification.
	template <typename T>
	void store_bits(T & object, typename Encoding<T>::Storage bits)
	{
		const volatile typename Encoding<T>::Storage sink = bits;
		const typename Encoding<T>::Storage loaded		  = sink;
		std::memcpy(&object, &loaded, sizeof object);
	}

	// Reads the encoding of an object byte for byte.
	template <typename T>
	typename Encoding<T>::Storage bits_of(const T & object)
	{
		typename Encoding<T>::Storage bits{};
		std::memcpy(&bits, &object, sizeof bits);
		return bits;
	}

	// A caller that receives the value by value, so it arrives in a floating-point register. On such a value Clang
	// at -O1 and above can replace an integer test of the bits with a floating-point comparison. The function stays
	// out of line so the optimizer cannot see where the value came from. It records the bits it received before
	// classifying them, because passing a value by value can change a signaling NaN on some targets, such as x87.
	template <typename Path, typename T>
	CCM_NEVER_INLINE bool classify_register_value(T value, typename Encoding<T>::Storage & received)
	{
		received = bits_of(value);
		return Path::classify(value);
	}

	class ScopedErrno
	{
	public:
		ScopedErrno() : saved_(errno) {}

		ScopedErrno(const ScopedErrno &)			 = delete;
		ScopedErrno & operator=(const ScopedErrno &) = delete;

		~ScopedErrno()
		{
			errno = saved_;
		}

	private:
		int saved_;
	};

	// Gives the caller back its floating-point environment and then its errno, also when an ASSERT returns early.
	class ScopedCallerState
	{
	public:
		[[nodiscard]] bool active() const
		{
			return environment_.active();
		}

	private:
		ScopedErrno errno_; // Declared first so that it is restored last.
		ccm::test::ScopedFenvEnvironment environment_;
	};

	// No flags, each flag alone, and all flags. The C library may raise FE_INEXACT along with FE_OVERFLOW or
	// FE_UNDERFLOW, so the tests compare against the flags read back after raising rather than against this mask.
	constexpr int flag_states[] = {
		0,
		FE_INVALID,
		FE_DIVBYZERO,
		FE_OVERFLOW,
		FE_UNDERFLOW,
		FE_INEXACT,
#ifdef FE_DENORMALOPERAND
		FE_DENORMALOPERAND, // x86 extension, raised by a floating-point comparison with a subnormal operand
#endif
		FE_ALL_EXCEPT,
	};

	constexpr int errno_states[] = {0, ERANGE};

	struct Observation
	{
		bool ready;
		int flags_before;
		bool result;
		int errno_after;
		int flags_after;
		int mode_after;
	};

	// Sets the flags and errno for one call, makes the call and reads the state right after it. Only integer work
	// runs between reading the flags before the call and reading them after it.
	template <typename Classify>
	Observation observe(int raised, int errno_value, Classify classify)
	{
		Observation observation{};
		observation.ready		 = std::feclearexcept(FE_ALL_EXCEPT) == 0 && std::feraiseexcept(raised) == 0;
		observation.flags_before = std::fetestexcept(FE_ALL_EXCEPT);
		observation.ready		 = observation.ready && (observation.flags_before & raised) == raised;
		errno					 = errno_value;
		observation.result		 = classify();
		observation.errno_after	 = errno;
		observation.flags_after	 = std::fetestexcept(FE_ALL_EXCEPT);
		observation.mode_after	 = std::fegetround();
		return observation;
	}

	template <typename Storage>
	void expect_unchanged(const Observation & observation, bool expected, int errno_value, Storage bits, const char * path)
	{
		EXPECT_EQ(observation.result, expected) << path << ": wrong result for " << std::hex << bits;
		EXPECT_EQ(observation.flags_after, observation.flags_before) << path << ": flags changed for " << std::hex << bits;
		EXPECT_EQ(observation.errno_after, errno_value) << path << ": errno changed for " << std::hex << bits;
		EXPECT_EQ(observation.mode_after, FE_TONEAREST) << path << ": rounding mode changed for " << std::hex << bits;
	}

	template <typename Path, typename T, std::size_t N>
	void expect_runtime_classification(const Case<typename Encoding<T>::Storage> (&cases)[N])
	{
		for (const auto & test_case : cases)
		{
			T value{};
			store_bits(value, test_case.bits);
			ASSERT_EQ(bits_of(value), test_case.bits) << "input encoding";
			EXPECT_EQ(Path::classify(value), test_case.subnormal) << Path::name << ": " << std::hex << test_case.bits;
		}
	}

	// Classifies every biased exponent with several fractions and both signs. The expected result comes from the
	// fields alone, and std::fpclassify serves as a second reference.
	template <typename Path, typename T>
	void expect_every_exponent_classified()
	{
		// std::fpclassify may compare the value and raise flags, so the caller's state is restored afterward.
		const ScopedCallerState state;
		ASSERT_TRUE(state.active());

		using E					  = Encoding<T>;
		using Storage			  = typename E::Storage;
		const Storage fractions[] = {0, 1, E::fraction_mask >> 1U, E::fraction_mask};
		for (Storage exponent = 0; exponent <= E::max_biased_exp; ++exponent)
		{
			for (const Storage fraction : fractions)
			{
				for (const Storage sign : {Storage{0}, E::sign_bit})
				{
					const Storage bits = sign | (exponent << E::fraction_length) | fraction;
					T value{};
					store_bits(value, bits);
					ASSERT_EQ(bits_of(value), bits) << "input encoding";

					const bool expected	  = exponent == 0 && fraction != 0;
					const bool result	  = Path::classify(value);
					const bool std_result = std::fpclassify(value) == FP_SUBNORMAL;
					EXPECT_EQ(result, expected) << Path::name << ": " << std::hex << bits;
					EXPECT_EQ(std_result, expected) << "std::fpclassify: " << std::hex << bits;
				}
			}
		}
	}

	// The contract test. Each input is built in place and checked before use, and the function reads it through a
	// reference, so the result does not depend on how the target copies floating-point values.
	template <typename Path, typename T, std::size_t N>
	void expect_environment_preserved_in_place(const Case<typename Encoding<T>::Storage> (&cases)[N])
	{
		const ScopedCallerState state;
		ASSERT_TRUE(state.active());
		ASSERT_EQ(std::fesetround(FE_TONEAREST), 0);

		for (const auto & test_case : cases)
		{
			T value{};
			store_bits(value, test_case.bits);
			ASSERT_EQ(bits_of(value), test_case.bits) << "input encoding";

			for (const int raised : flag_states)
			{
				for (const int errno_value : errno_states)
				{
					const Observation observation = observe(raised,
															errno_value,
															[&value]
															{
																return Path::classify(value);
															});
					ASSERT_TRUE(observation.ready) << "could not raise " << std::hex << raised;
					expect_unchanged(observation, test_case.subnormal, errno_value, test_case.bits, Path::name);
				}
			}
			EXPECT_EQ(bits_of(value), test_case.bits) << Path::name << ": the classification changed its argument";
		}
	}

	// A signaling NaN has an all-ones exponent, a nonzero fraction and a clear quiet bit.
	template <typename T>
	constexpr bool is_signaling_nan(typename Encoding<T>::Storage bits)
	{
		using E					= Encoding<T>;
		using Storage			= typename E::Storage;
		const Storage exponent	= (bits >> E::fraction_length) & E::max_biased_exp;
		const Storage fraction	= bits & E::fraction_mask;
		const Storage quiet_bit = Storage{1} << (E::fraction_length - 1);
		return exponent == E::max_biased_exp && fraction != 0 && (fraction & quiet_bit) == 0;
	}

	// The regression test for the optimizer problem. The value is copied into a register by the call, which is the
	// one floating-point copy inside the measurement. A target may quiet a signaling NaN on the way, as x87 loads do.
	// The flags for such an input are not checked here, and the input is listed in altered; the in-place test still
	// checks it. Any other changed encoding is a failure.
	template <typename Path, typename T, std::size_t N>
	void expect_environment_preserved_in_register(const Case<typename Encoding<T>::Storage> (&cases)[N], std::ostringstream & altered)
	{
		const ScopedCallerState state;
		ASSERT_TRUE(state.active());
		ASSERT_EQ(std::fesetround(FE_TONEAREST), 0);

		for (const auto & test_case : cases)
		{
			T value{};
			store_bits(value, test_case.bits);
			ASSERT_EQ(bits_of(value), test_case.bits) << "input encoding";

			bool preserved = true;
			for (const int raised : flag_states)
			{
				for (const int errno_value : errno_states)
				{
					typename Encoding<T>::Storage received{};
					const Observation observation = observe(raised,
															errno_value,
															[&value, &received]
															{
																return classify_register_value<Path>(value, received);
															});
					ASSERT_TRUE(observation.ready) << "could not raise " << std::hex << raised;
					if (received != test_case.bits)
					{
						EXPECT_TRUE(is_signaling_nan<T>(test_case.bits))
							<< Path::name << ": passing the value changed " << std::hex << test_case.bits << " to " << received;
						preserved = false;
						continue;
					}
					expect_unchanged(observation, test_case.subnormal, errno_value, test_case.bits, Path::name);
				}
			}
			if (!preserved)
			{
				altered << ' ' << Path::name << ':' << std::hex << test_case.bits;
			}
		}
	}

	template <typename Integer>
	constexpr bool integer_extremes_are_not_subnormal()
	{
		return !(ccm::issubnormal)(Integer{0}) && !(ccm::issubnormal)(Integer{1}) && !(ccm::issubnormal)(std::numeric_limits<Integer>::min()) &&
			   !(ccm::issubnormal)(std::numeric_limits<Integer>::max());
	}

	// An integer is classified as if converted to double. The conversion happens here, in the test.
	template <typename Integer>
	void expect_integer_matches_double()
	{
		// Converting a large integer raises FE_INEXACT, so the caller's state is restored afterward.
		const ScopedCallerState state;
		ASSERT_TRUE(state.active());

		const Integer values[] = {Integer{0}, Integer{1}, std::numeric_limits<Integer>::min(), std::numeric_limits<Integer>::max()};
		for (const Integer value : values)
		{
			const volatile Integer sink = value;
			const Integer runtime		= sink;
			const double converted		= static_cast<double>(runtime);
			EXPECT_EQ((ccm::issubnormal)(runtime), (ccm::issubnormal)(converted)) << +value;
			EXPECT_FALSE((ccm::issubnormal)(runtime)) << +value;
		}
	}

	// Where the runtime builtin is not used, the public function must run the portable kernel. It must then give the
	// kernel's result for every test case and for each exponent field with several fractions.
	template <typename T, std::size_t N>
	void expect_public_matches_kernel(const Case<typename Encoding<T>::Storage> (&cases)[N])
	{
		using E		  = Encoding<T>;
		using Storage = typename E::Storage;

		const auto expect_same = [](Storage bits)
		{
			T value{};
			store_bits(value, bits);
			ASSERT_EQ(bits_of(value), bits) << "input encoding";
			EXPECT_EQ(PublicPath::classify(value), KernelPath::classify(value)) << std::hex << bits;
		};

		for (const auto & test_case : cases)
		{
			expect_same(test_case.bits);
		}
		const Storage fractions[] = {0, 1, E::fraction_mask >> 1U, E::fraction_mask};
		for (Storage exponent = 0; exponent <= E::max_biased_exp; ++exponent)
		{
			for (const Storage fraction : fractions)
			{
				for (const Storage sign : {Storage{0}, E::sign_bit})
				{
					expect_same(sign | (exponent << E::fraction_length) | fraction);
				}
			}
		}
	}

	// Checks the runtime path the header selected: the whole contract on the builtin wrapper where it is used, and
	// agreement with the portable kernel otherwise.
	template <typename T, std::size_t N>
	void expect_runtime_path_verified(const Case<typename Encoding<T>::Storage> (&cases)[N], std::ostringstream & altered)
	{
		if constexpr (builtin::has_runtime_issubnormal<T>)
		{
			expect_runtime_classification<BuiltinPath, T>(cases);
			expect_every_exponent_classified<BuiltinPath, T>();
			expect_environment_preserved_in_place<BuiltinPath, T>(cases);
			expect_environment_preserved_in_register<BuiltinPath, T>(cases, altered);
		}
		else
		{
			expect_public_matches_kernel<T>(cases);
		}
	}

	// Records the inputs whose encoding changed on the way into a call, so that the report shows them.
	void report_altered(const std::ostringstream & altered)
	{
		if (altered.str().empty())
		{
			return;
		}
		::testing::Test::RecordProperty("issubnormal_altered_register_encodings", altered.str());
		std::cout << "[ issubnormal ] passing by value quieted these signaling NaNs, so their flags were checked only in place:" << altered.str() << '\n';
	}

	const char * path_name(bool builtin_selected)
	{
		return builtin_selected ? "builtin" : "portable kernel";
	}
} // namespace

TEST(CcmathCompareTests, IsSubnormalImplementationPath)
{
	// The builtin is used for float and double only.
	static_assert(!builtin::has_constexpr_issubnormal<long double> && !builtin::has_runtime_issubnormal<long double>);

#ifdef CCM_CONFIG_DETERMINISTIC
	// Deterministic mode always uses the portable kernel.
	static_assert(!builtin::has_constexpr_issubnormal<float> && !builtin::has_constexpr_issubnormal<double>);
	static_assert(!builtin::has_runtime_issubnormal<float> && !builtin::has_runtime_issubnormal<double>);
#endif

	// Where the compiler reports the builtin, outside deterministic mode, the header must select it. The runtime
	// builtin is selected only on targets whose floating-point loads keep the bits.
#if !defined(CCM_CONFIG_DETERMINISTIC) && defined(__clang__) && defined(__has_constexpr_builtin)
	#if __has_constexpr_builtin(__builtin_issubnormal)
	static_assert(builtin::has_constexpr_issubnormal<float> && builtin::has_constexpr_issubnormal<double>);
	#endif
#endif
#if !defined(CCM_CONFIG_DETERMINISTIC) && defined(__clang__) && defined(__has_builtin) && ((defined(__x86_64__) && defined(__SSE2__)) || defined(__aarch64__))
	#if __has_builtin(__builtin_issubnormal)
	static_assert(builtin::has_runtime_issubnormal<float> && builtin::has_runtime_issubnormal<double>);
	#endif
#endif

	const char * const constant_path = path_name(builtin::has_constexpr_issubnormal<float> && builtin::has_constexpr_issubnormal<double>);
	const char * const runtime_path	 = path_name(builtin::has_runtime_issubnormal<float> && builtin::has_runtime_issubnormal<double>);
	RecordProperty("issubnormal_constant_path", constant_path);
	RecordProperty("issubnormal_runtime_path", runtime_path);
	std::cout << "[ issubnormal ] constant evaluation: " << constant_path << ", runtime: " << runtime_path << '\n';
}

TEST(CcmathCompareTests, IsSubnormalConstantEvaluation)
{
	// The public function uses the constexpr builtin where it exists, so this also compares it with the kernel.
	static_assert(classifies_all<float>(float_cases));
	static_assert(classifies_all<double>(double_cases));
	static_assert(constexpr_builtin_matches_kernel<float>());
	static_assert(constexpr_builtin_matches_kernel<double>());

	static_assert((ccm::issubnormal)(std::numeric_limits<float>::denorm_min()));
	static_assert((ccm::issubnormal)(std::numeric_limits<double>::denorm_min()));
	static_assert(!(ccm::issubnormal)(std::numeric_limits<float>::min()));
	static_assert(!(ccm::issubnormal)(std::numeric_limits<double>::min()));
	static_assert(!(ccm::issubnormal)(-0.0F));
	static_assert(!(ccm::issubnormal)(-0.0));
	static_assert(!(ccm::issubnormal)(std::numeric_limits<float>::signaling_NaN()));
	static_assert(!(ccm::issubnormal)(std::numeric_limits<double>::signaling_NaN()));
}

TEST(CcmathCompareTests, IsSubnormalFloatRuntime)
{
	expect_runtime_classification<PublicPath, float>(float_cases);
	expect_runtime_classification<KernelPath, float>(float_cases);
}

TEST(CcmathCompareTests, IsSubnormalDoubleRuntime)
{
	expect_runtime_classification<PublicPath, double>(double_cases);
	expect_runtime_classification<KernelPath, double>(double_cases);
}

TEST(CcmathCompareTests, IsSubnormalEveryExponent)
{
	expect_every_exponent_classified<PublicPath, float>();
	expect_every_exponent_classified<KernelPath, float>();
	expect_every_exponent_classified<PublicPath, double>();
	expect_every_exponent_classified<KernelPath, double>();
}

TEST(CcmathCompareTests, IsSubnormalWidenedFloat)
{
	static_assert(widening_is_exact_and_never_subnormal());

	// Converting a subnormal can raise the x86 denormal operand flag, so the caller's state is restored afterward.
	const ScopedCallerState state;
	ASSERT_TRUE(state.active());

	for (const WideningCase & test_case : widening_cases)
	{
		float narrow{};
		store_bits(narrow, test_case.narrow);
		ASSERT_EQ(bits_of(narrow), test_case.narrow) << "input encoding";

		const double wide = static_cast<double>(narrow);
		EXPECT_EQ(bits_of(wide), test_case.wide) << std::hex << test_case.narrow;
		EXPECT_EQ((ccm::issubnormal)(narrow), test_case.narrow_is_subnormal) << std::hex << test_case.narrow;
		EXPECT_FALSE((ccm::issubnormal)(wide)) << std::hex << test_case.narrow;
	}
}

TEST(CcmathCompareTests, IsSubnormalIntegers)
{
	static_assert(integer_extremes_are_not_subnormal<bool>());
	static_assert(integer_extremes_are_not_subnormal<char>());
	static_assert(integer_extremes_are_not_subnormal<signed char>());
	static_assert(integer_extremes_are_not_subnormal<unsigned char>());
	static_assert(integer_extremes_are_not_subnormal<short>());
	static_assert(integer_extremes_are_not_subnormal<unsigned short>());
	static_assert(integer_extremes_are_not_subnormal<int>());
	static_assert(integer_extremes_are_not_subnormal<unsigned int>());
	static_assert(integer_extremes_are_not_subnormal<long>());
	static_assert(integer_extremes_are_not_subnormal<unsigned long>());
	static_assert(integer_extremes_are_not_subnormal<long long>());
	static_assert(integer_extremes_are_not_subnormal<unsigned long long>());
	static_assert(!(ccm::issubnormal)(-1));

	expect_integer_matches_double<signed char>();
	expect_integer_matches_double<unsigned char>();
	expect_integer_matches_double<int>();
	expect_integer_matches_double<unsigned int>();
	expect_integer_matches_double<long long>();
	expect_integer_matches_double<unsigned long long>();
}

TEST(CcmathCompareTests, IsSubnormalPreservesFloatEnvironment)
{
	const ScopedCallerState runner;
	ASSERT_TRUE(runner.active());

	// The helpers must give back this caller state: a directed rounding mode, a raised flag and a marker in errno.
	ASSERT_EQ(std::fesetround(FE_UPWARD), 0);
	ASSERT_TRUE(ccm::test::ClearFenvExceptions());
	ASSERT_EQ(std::feraiseexcept(FE_INEXACT), 0);
	const int flags_before = std::fetestexcept(FE_ALL_EXCEPT);
	errno				   = EDOM;

	expect_environment_preserved_in_place<PublicPath, float>(float_cases);
	expect_environment_preserved_in_place<PublicPath, double>(double_cases);
	// The public function may use the builtin, so the portable kernel is measured on its own as well.
	expect_environment_preserved_in_place<KernelPath, float>(float_cases);
	expect_environment_preserved_in_place<KernelPath, double>(double_cases);

	const int errno_after = errno;
	const int flags_after = std::fetestexcept(FE_ALL_EXCEPT);
	const int mode_after  = std::fegetround();
	EXPECT_EQ(errno_after, EDOM);
	EXPECT_EQ(flags_after, flags_before);
	EXPECT_EQ(mode_after, FE_UPWARD);
}

TEST(CcmathCompareTests, IsSubnormalRegisterArgumentPreservesFloatEnvironment)
{
	std::ostringstream altered;
	expect_environment_preserved_in_register<PublicPath, float>(float_cases, altered);
	expect_environment_preserved_in_register<PublicPath, double>(double_cases, altered);
	expect_environment_preserved_in_register<KernelPath, float>(float_cases, altered);
	expect_environment_preserved_in_register<KernelPath, double>(double_cases, altered);
	report_altered(altered);
}

TEST(CcmathCompareTests, IsSubnormalRuntimePath)
{
	std::ostringstream altered;
	expect_runtime_path_verified<float>(float_cases, altered);
	expect_runtime_path_verified<double>(double_cases, altered);
	report_altered(altered);
}

TEST(CcmathCompareTests, IsSubnormalIntegerPreservesFloatEnvironment)
{
	// Converting this value to double would be inexact. The integer overload does not convert.
	const ScopedCallerState state;
	ASSERT_TRUE(state.active());
	ASSERT_EQ(std::fesetround(FE_TONEAREST), 0);

	const volatile unsigned long long sink = std::numeric_limits<unsigned long long>::max();
	const unsigned long long value		   = sink;
	for (const int raised : flag_states)
	{
		for (const int errno_value : errno_states)
		{
			const Observation observation = observe(raised,
													errno_value,
													[&value]
													{
														return (ccm::issubnormal)(value);
													});
			ASSERT_TRUE(observation.ready) << "could not raise " << std::hex << raised;
			expect_unchanged(observation, false, errno_value, value, "integer");
		}
	}
}
