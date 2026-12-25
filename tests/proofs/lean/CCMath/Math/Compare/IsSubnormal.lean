/-
Copyright (c) Ian Pike
Copyright (c) CCMath contributors

CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
See LICENSE for more information.

SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
-/

import CCMath.FP.FPBits

/-!
# The subnormal test of ccm::issubnormal

`issubnormal_gen` in `include/ccmath/math/compare/__issubnormal/kernel.hpp` returns
`bits.is_subnormal() && bits.get_mantissa() != 0`. `implemented` is that test written with the FPBits
operations, which model fp_bits.hpp.

The specification `Subnormal` does not use those operations. It asks for the real number that the
encoding denotes under `decode` (IEEE 754-2019 section 3.4) and requires 0 < |x| < 2 ^ emin, where
2 ^ emin = 2 ^ (1 - bias) is the smallest positive normal value, `std::numeric_limits<T>::min()`.
Infinities and NaNs denote no real number, so they never satisfy it.

For binary32 and binary64 the two agree on every encoding of either sign. The corollaries show that the
test is false for both zeros, every normal number, both infinities and every NaN.

These theorems are about the values of encodings. They say nothing about how a compiler evaluates the
test, about the builtin path, or about errno and the floating-point exception flags. The unit tests in
`tests/src/math/compare/issubnormal_test.cpp` check those.
-/

namespace CCMath.Math.Compare.IsSubnormal

open CCMath.FP CCMath.FP.FPBits

/-- The kernel's test: a zero exponent field and a nonzero fraction. -/
def implemented (f : Format) (x : Word f) : Bool :=
  isSubnormal f x && getMantissa f x != 0

/-- The smallest positive normal value of a binary interchange format, 2 ^ emin with emin = 1 - bias. -/
def minNormal (L : Layout) : Rat :=
  (2 : Rat) ^ (1 - L.exponentBias)

/-- The encoding denotes a real number x with 0 < |x| < 2 ^ emin. -/
def Subnormal (L : Layout) (bits : BitVec L.storageLength) : Prop :=
  ∃ q, (decode L bits).value = some q ∧ 0 < q.abs ∧ q.abs < minNormal L

private theorem abs_signed (s : Bool) {a : Rat} (h : 0 ≤ a) : ((if s then -1 else 1) * a).abs = a := by
  cases s
  · simp only [Bool.false_eq_true, ite_false, Rat.one_mul, Rat.abs_of_nonneg h]
  · simp only [ite_true, Rat.neg_mul, Rat.one_mul, Rat.abs_neg, Rat.abs_of_nonneg h]

private theorem two_pos (e : Int) : (0 : Rat) < (2 : Rat) ^ e :=
  Rat.zpow_pos (by decide)

private theorem two_pow_split (a b : Int) : (2 : Rat) ^ (a + b) = (2 : Rat) ^ a * (2 : Rat) ^ b :=
  Rat.zpow_add (by decide) a b

private theorem two_pow_nat (n : Nat) : (2 : Rat) ^ (n : Int) = ((2 ^ n : Nat) : Rat) := by
  rw [Rat.zpow_natCast, Rat.natCast_pow]
  rfl

/-- A subnormal significand T < 2 ^ p, scaled by 2 ^ (emin - p), stays below 2 ^ emin. -/
private theorem subnormal_lt (p : Nat) (emin : Int) {t : Nat} (ht : t < 2 ^ p) :
    (t : Rat) * (2 : Rat) ^ (emin - p) < (2 : Rat) ^ emin := by
  have hsplit : (2 : Rat) ^ emin = (2 : Rat) ^ (p : Int) * (2 : Rat) ^ (emin - p) := by
    rw [← two_pow_split]
    congr 1
    omega
  rw [hsplit, two_pow_nat]
  exact Rat.mul_lt_mul_of_pos_right (Rat.natCast_lt_natCast.mpr ht) (two_pos _)

/-- A normal number (2 ^ p + T) * 2 ^ (E - bias - p) with E ≥ 1 is at least 2 ^ emin, emin = 1 - bias. -/
private theorem normal_ge (p e : Nat) (bias : Int) (t : Nat) (he : 1 ≤ e) :
    (2 : Rat) ^ (1 - bias) ≤ ((2 ^ p + t : Nat) : Rat) * (2 : Rat) ^ ((e : Int) - bias - p) := by
  -- 2 ^ p * 2 ^ (E - bias - p) = 2 ^ (1 - bias) * 2 ^ (E - 1)
  have hsame : (2 : Rat) ^ (p : Int) * (2 : Rat) ^ ((e : Int) - bias - p) =
      (2 : Rat) ^ (1 - bias) * (2 : Rat) ^ ((e - 1 : Nat) : Int) := by
    rw [← two_pow_split, ← two_pow_split]
    congr 1
    omega
  have hone : (1 : Rat) ≤ (2 : Rat) ^ ((e - 1 : Nat) : Int) := by
    rw [two_pow_nat]
    exact Rat.natCast_le_natCast.mpr (Nat.one_le_two_pow)
  have hlow : (2 : Rat) ^ (1 - bias) ≤ (2 : Rat) ^ (1 - bias) * (2 : Rat) ^ ((e - 1 : Nat) : Int) := by
    have h := Rat.mul_le_mul_of_nonneg_left hone (Rat.le_of_lt (two_pos (1 - bias)))
    rwa [Rat.mul_one] at h
  have hsig : (2 : Rat) ^ (p : Int) ≤ ((2 ^ p + t : Nat) : Rat) := by
    rw [two_pow_nat]
    exact Rat.natCast_le_natCast.mpr (Nat.le_add_right _ _)
  have hup := Rat.mul_le_mul_of_nonneg_right hsig (Rat.le_of_lt (two_pos ((e : Int) - bias - p)))
  rw [hsame] at hup
  exact Rat.le_trans hlow hup

/-- The fraction test of the kernel reads the whole significand field when there is no explicit bit. -/
private theorem mantissa_ne_zero (f : Format) (hfrac : f.layout.fractionLength = f.layout.significandLength)
    (x : Word f) : (getMantissa f x != 0) = decide (T f x ≠ 0) := by
  have hm := mantissa_fields f x
  rw [hfrac, Nat.mod_eq_of_lt (BitVec.isLt _)] at hm
  have hiff : getMantissa f x = 0 ↔ T f x = 0 := by
    rw [BitVec.toNat_eq, hm]
    simp
  rw [Bool.eq_iff_iff, bne_iff_ne, decide_eq_true_eq, ne_eq, ne_eq, hiff]

/-- The value of a signed finite datum has the magnitude as its absolute value. -/
private theorem value_finite (s : Bool) (m : Nat) (e : Int) (q : Rat) :
    Datum.value ⟨s, .finite m e⟩ = some q ↔ q = (if s then -1 else 1) * ((m : Rat) * (2 : Rat) ^ e) := by
  simp only [Datum.value, Option.some.injEq]
  exact eq_comm

/-- For a binary interchange format, the kernel's test holds exactly when the encoding is subnormal. -/
theorem implemented_iff_subnormal (f : Format) (hfrac : f.layout.fractionLength = f.layout.significandLength)
    (hexp : 0 < f.layout.exponentLength) (x : Word f) : implemented f x = true ↔ Subnormal f.layout x := by
  have hT : T f x < 2 ^ f.layout.significandLength := BitVec.isLt _
  have hmax0 : 2 ^ f.layout.exponentLength - 1 ≠ 0 := by
    have := Nat.pow_le_pow_right (show 0 < 2 by decide) hexp
    omega
  have hdec : decode f.layout x =
      ⟨(fields f.layout x).sign, interchangeMagnitude f.layout (E f x) (T f x)⟩ := rfl
  rw [implemented, subnormal_fields, mantissa_ne_zero f hfrac, Subnormal, hdec]
  simp only [Bool.and_eq_true, decide_eq_true_eq]
  by_cases hmax : E f x = 2 ^ f.layout.exponentLength - 1
  · -- An infinity or a NaN denotes no real number.
    have h0 : E f x ≠ 0 := by omega
    have hnone : ∀ q, Datum.value ⟨(fields f.layout x).sign, interchangeMagnitude f.layout (E f x) (T f x)⟩ ≠ some q := by
      intro q
      by_cases ht : T f x = 0 <;> simp [interchangeMagnitude, hmax, ht, Datum.value]
    constructor
    · intro ⟨he, _⟩
      exact absurd he h0
    · intro ⟨q, hq, _⟩
      exact absurd hq (hnone q)
  · by_cases h0 : E f x = 0
    · -- E = 0: the value is T * 2 ^ (emin - p), below 2 ^ emin, and zero only for T = 0.
      have hmag : interchangeMagnitude f.layout (E f x) (T f x) =
          .finite (T f x) (1 - f.layout.exponentBias - f.layout.significandLength) := by
        simp [interchangeMagnitude, h0, Ne.symm hmax0]
      rw [hmag]
      simp only [value_finite, exists_eq_left, h0, true_and]
      rw [abs_signed _ (Datum.magnitude_value_nonneg _ _)]
      constructor
      · intro ht
        exact ⟨Rat.mul_pos (Rat.natCast_pos.mpr (Nat.pos_of_ne_zero ht)) (two_pos _),
          subnormal_lt f.layout.significandLength (1 - f.layout.exponentBias) hT⟩
      · intro ⟨hpos, _⟩ ht
        rw [ht] at hpos
        simp at hpos
    · -- 0 < E < max: a normal number, at least 2 ^ emin.
      have hmag : interchangeMagnitude f.layout (E f x) (T f x) =
          .finite (2 ^ f.layout.significandLength + T f x) (E f x - f.layout.exponentBias - f.layout.significandLength) := by
        simp [interchangeMagnitude, h0, hmax]
      rw [hmag]
      simp only [value_finite, exists_eq_left, h0, false_and, false_iff, not_and]
      rw [abs_signed _ (Datum.magnitude_value_nonneg _ _)]
      intro _ hlt
      have hge := normal_ge f.layout.significandLength (E f x) f.layout.exponentBias (T f x)
        (Nat.one_le_iff_ne_zero.mpr h0)
      exact Rat.not_lt.mpr hge hlt

/-! ## Exclusions, stated with the FPBits classifiers -/

/-- Both signed zeros fail the test. -/
theorem not_implemented_of_isZero (f : Format) (hfrac : f.layout.fractionLength = f.layout.significandLength)
    (x : Word f) (h : isZero f x = true) : implemented f x = false := by
  have hz : (expSigBits f x).toNat = 0 := by
    simp only [isZero, beq_iff_eq] at h
    rw [h]
    simp
  rw [expSigBits_toNat] at hz
  have ht : T f x = 0 := by omega
  rw [implemented, mantissa_ne_zero f hfrac]
  simp [ht]

/-- Normal numbers fail the test, because their exponent field is not zero. -/
theorem not_implemented_of_isNormal (f : Format) (hbit : f.explicitBit = false) (x : Word f)
    (h : isNormal f x = true) : implemented f x = false := by
  simp only [isNormal, hbit, Bool.false_eq_true, ite_false, Bool.and_eq_true, Bool.not_eq_true'] at h
  simp [implemented, h.2]

/-- An encoding that denotes no real number fails the test. -/
private theorem not_implemented_of_value_none (f : Format) (hfrac : f.layout.fractionLength = f.layout.significandLength)
    (hexp : 0 < f.layout.exponentLength) (x : Word f) (h : (decode f.layout x).value = none) :
    implemented f x = false := by
  cases himp : implemented f x
  · rfl
  · obtain ⟨q, hq, _⟩ := (implemented_iff_subnormal f hfrac hexp x).mp himp
    rw [h] at hq
    cases hq

/-- Both infinities fail the test. -/
theorem not_implemented_of_isInf (f : Format) (hbit : f.explicitBit = false)
    (hfrac : f.layout.fractionLength = f.layout.significandLength) (hexp : 0 < f.layout.exponentLength)
    (x : Word f) (h : isInf f x = true) : implemented f x = false := by
  have hmag := (isInf_iff f x).mp h
  simp only [datum, hbit, Bool.false_eq_true, ite_false] at hmag
  apply not_implemented_of_value_none f hfrac hexp x
  rcases hd : decode f.layout x with ⟨s, m⟩
  rw [hd] at hmag
  change m = .infinite at hmag
  subst hmag
  rfl

/-- Every NaN, quiet or signaling, of either sign, fails the test. -/
theorem not_implemented_of_isNaN (f : Format) (hbit : f.explicitBit = false)
    (hfrac : f.layout.fractionLength = f.layout.significandLength) (hexp : 0 < f.layout.exponentLength)
    (x : Word f) (h : isNaN f x = true) : implemented f x = false := by
  have hmag := (isNaN_iff f x).mp h
  simp only [datum, hbit, Bool.false_eq_true, ite_false] at hmag
  apply not_implemented_of_value_none f hfrac hexp x
  rcases hd : decode f.layout x with ⟨s, m⟩
  rw [hd] at hmag
  rcases hmag with ⟨p, hp⟩ | hu
  · change m = .nan p at hp
    subst hp
    rfl
  · change m = .unsupported at hu
    subst hu
    rfl

/-! ## binary32 and binary64 -/

theorem binary32_iff (x : Word .binary32) : implemented .binary32 x = true ↔ Subnormal Layout.binary32 x :=
  implemented_iff_subnormal .binary32 (by decide) (by decide) x

theorem binary64_iff (x : Word .binary64) : implemented .binary64 x = true ↔ Subnormal Layout.binary64 x :=
  implemented_iff_subnormal .binary64 (by decide) (by decide) x

/-- The smallest positive normal values are 2 ^ -126 and 2 ^ -1022, `std::numeric_limits<T>::min()`. -/
theorem minNormal_binary32 : minNormal Layout.binary32 = (2 : Rat) ^ (-126 : Int) := by decide +kernel
theorem minNormal_binary64 : minNormal Layout.binary64 = (2 : Rat) ^ (-1022 : Int) := by decide +kernel

theorem binary32_excludes (x : Word .binary32)
    (h : isZero .binary32 x = true ∨ isNormal .binary32 x = true ∨ isInf .binary32 x = true ∨ isNaN .binary32 x = true) :
    implemented .binary32 x = false := by
  rcases h with h | h | h | h
  · exact not_implemented_of_isZero .binary32 (by decide) x h
  · exact not_implemented_of_isNormal .binary32 (by decide) x h
  · exact not_implemented_of_isInf .binary32 (by decide) (by decide) (by decide) x h
  · exact not_implemented_of_isNaN .binary32 (by decide) (by decide) (by decide) x h

theorem binary64_excludes (x : Word .binary64)
    (h : isZero .binary64 x = true ∨ isNormal .binary64 x = true ∨ isInf .binary64 x = true ∨ isNaN .binary64 x = true) :
    implemented .binary64 x = false := by
  rcases h with h | h | h | h
  · exact not_implemented_of_isZero .binary64 (by decide) x h
  · exact not_implemented_of_isNormal .binary64 (by decide) x h
  · exact not_implemented_of_isInf .binary64 (by decide) (by decide) (by decide) x h
  · exact not_implemented_of_isNaN .binary64 (by decide) (by decide) (by decide) x h

/-- The boundary encodings of the unit tests, checked by evaluation. -/
theorem binary32_boundaries :
    implemented .binary32 0x00000000#32 = false ∧ implemented .binary32 0x80000000#32 = false ∧
    implemented .binary32 0x00000001#32 = true ∧ implemented .binary32 0x80000001#32 = true ∧
    implemented .binary32 0x007FFFFF#32 = true ∧ implemented .binary32 0x807FFFFF#32 = true ∧
    implemented .binary32 0x00800000#32 = false ∧ implemented .binary32 0x80800000#32 = false ∧
    implemented .binary32 0x7F800000#32 = false ∧ implemented .binary32 0x7FC00000#32 = false ∧
    implemented .binary32 0x7F800001#32 = false := by decide +kernel

theorem binary64_boundaries :
    implemented .binary64 0x0000000000000000#64 = false ∧ implemented .binary64 0x8000000000000000#64 = false ∧
    implemented .binary64 0x0000000000000001#64 = true ∧ implemented .binary64 0x8000000000000001#64 = true ∧
    implemented .binary64 0x000FFFFFFFFFFFFF#64 = true ∧ implemented .binary64 0x800FFFFFFFFFFFFF#64 = true ∧
    implemented .binary64 0x0010000000000000#64 = false ∧ implemented .binary64 0x8010000000000000#64 = false ∧
    implemented .binary64 0x7FF0000000000000#64 = false ∧ implemented .binary64 0x7FF8000000000000#64 = false ∧
    implemented .binary64 0x7FF0000000000001#64 = false := by decide +kernel

end CCMath.Math.Compare.IsSubnormal
