/-
Copyright (c) Ian Pike
Copyright (c) CCMath contributors

CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
See LICENSE for more information.

SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
-/

/-!
# Storage layout of `FPBits`

Model of `FPLayout` and `FPStorage` from
`include/ccmath/__internal/support/fp/fp_bits.hpp` and of `mask_trailing_ones` from
`include/ccmath/__internal/support/math_support.hpp`.

A value of `storage_type` is a `BitVec L.storageLength`. Bit `i` of the vector is the bit of
weight `2 ^ i` in the unsigned integer.
-/

namespace CCMath.FP

/-- `mask_trailing_ones<T, count>()` for an unsigned `T` of `w` bits. -/
def maskTrailingOnes (w count : Nat) : BitVec w :=
  if count = 0 then 0#w else BitVec.allOnes w >>> (w - count)

theorem getLsbD_maskTrailingOnes {w count : Nat} (h : count <= w) (i : Nat) :
    (maskTrailingOnes w count).getLsbD i = decide (i < count) := by
  unfold maskTrailingOnes
  split
  . next h0 => simp [h0]
  . simp only [BitVec.getLsbD_ushiftRight, BitVec.getLsbD_allOnes]
    apply decide_eq_decide.mpr
    omega

/-- The members of `FPLayout<fp_type>` and `FPStorage<fp_type>::storage_length`. -/
structure Layout where
  storageLength : Nat
  signLength : Nat
  exponentLength : Nat
  significandLength : Nat
  fractionLength : Nat
  deriving DecidableEq, Repr

namespace Layout

/-- `FPLayout<FPType::eBinary32>` with `std::uint32_t` storage. -/
def binary32 : Layout :=
  { storageLength := 32, signLength := 1, exponentLength := 8, significandLength := 23,
    fractionLength := 23 }

/-- `FPLayout<FPType::eBinary64>` with `std::uint64_t` storage. -/
def binary64 : Layout :=
  { storageLength := 64, signLength := 1, exponentLength := 11, significandLength := 52,
    fractionLength := 52 }

/-- `FPLayout<FPType::eBinary80>` with `types::uint128_t` storage. -/
def binary80 : Layout :=
  { storageLength := 128, signLength := 1, exponentLength := 15, significandLength := 64,
    fractionLength := 63 }

/-- `FPLayout<FPType::eBinary80>` when `__SIZEOF_LONG_DOUBLE__ == 12`, with 96-bit storage. -/
def binary80x96 : Layout :=
  { binary80 with storageLength := 96 }

/-- `FPLayout<FPType::eBinary128>` with `types::uint128_t` storage. -/
def binary128 : Layout :=
  { storageLength := 128, signLength := 1, exponentLength := 15, significandLength := 112,
    fractionLength := 112 }

variable (L : Layout)

/-- `FPStorage::total_length`. -/
def totalLength : Nat := L.signLength + L.exponentLength + L.significandLength

/-- Position of the sign bit, the shift count in `FPStorage::sign_mask`. -/
def signIndex : Nat := L.exponentLength + L.significandLength

/-- `FPStorage::exponent_bias`. -/
def exponentBias : Int := 2 ^ (L.exponentLength - 1) - 1

/-- `FPStorage::significand_mask`. -/
def significandMask : BitVec L.storageLength :=
  maskTrailingOnes L.storageLength L.significandLength

/-- `FPStorage::exponent_mask`. -/
def exponentMask : BitVec L.storageLength :=
  maskTrailingOnes L.storageLength L.exponentLength <<< L.significandLength

/-- `FPStorage::sign_mask`. -/
def signMask : BitVec L.storageLength :=
  maskTrailingOnes L.storageLength L.signLength <<< (L.exponentLength + L.significandLength)

/-- `FPStorage::exponent_significand_mask`. -/
def exponentSignificandMask : BitVec L.storageLength :=
  maskTrailingOnes L.storageLength (L.exponentLength + L.significandLength)

/-- `FPStorage::fp_bits_mask`. -/
def fpBitsMask : BitVec L.storageLength :=
  maskTrailingOnes L.storageLength L.totalLength

/-- `FPStorage::fraction_mask`. -/
def fractionMask : BitVec L.storageLength :=
  maskTrailingOnes L.storageLength L.fractionLength

/--
The layout has a one-bit sign and fits its storage. The second conjunct is the first
`static_assert` in `FPStorage`.
-/
structure WellFormed : Prop where
  signLength_eq : L.signLength = 1
  totalLength_le : L.totalLength <= L.storageLength

instance : Decidable L.WellFormed :=
  decidable_of_iff (L.signLength = 1 /\ L.totalLength <= L.storageLength)
    (Iff.intro (fun h => .mk h.1 h.2) (fun h => .intro h.1 h.2))

/-- The storage has no bit above the sign bit. -/
def Unpadded : Prop := L.totalLength = L.storageLength

instance : Decidable L.Unpadded := inferInstanceAs (Decidable (_ = _))

theorem binary32_wellFormed : binary32.WellFormed := by decide
theorem binary64_wellFormed : binary64.WellFormed := by decide
theorem binary80_wellFormed : binary80.WellFormed := by decide
theorem binary80x96_wellFormed : binary80x96.WellFormed := by decide
theorem binary128_wellFormed : binary128.WellFormed := by decide

theorem binary32_unpadded : binary32.Unpadded := by decide
theorem binary64_unpadded : binary64.Unpadded := by decide
theorem binary128_unpadded : binary128.Unpadded := by decide
theorem binary80_padded : Not binary80.Unpadded := by decide
theorem binary80x96_padded : Not binary80x96.Unpadded := by decide

variable {L}

/--
Closes a goal `a = b` between Boolean combinations of decided linear constraints over `Nat`.
-/
macro "bool_omega" : tactic =>
  `(tactic|
    (rw [Bool.eq_iff_iff]
     simp only [Bool.and_eq_true, Bool.or_eq_true, Bool.not_eq_true', decide_eq_true_eq,
       decide_eq_false_iff_not, Bool.false_eq_true, iff_false, iff_true]
     try simp only [signIndex, totalLength] at *
     omega))

theorem WellFormed.signIndex_lt (h : L.WellFormed) : L.signIndex < L.storageLength := by
  have h1 := h.signLength_eq
  have h2 := h.totalLength_le
  simp only [totalLength, signIndex] at *
  omega

theorem getLsbD_significandMask (h : L.WellFormed) (i : Nat) :
    L.significandMask.getLsbD i = decide (i < L.significandLength) := by
  have h2 := h.totalLength_le
  simp only [totalLength] at h2
  exact getLsbD_maskTrailingOnes (by omega) i

theorem getLsbD_exponentSignificandMask (h : L.WellFormed) (i : Nat) :
    L.exponentSignificandMask.getLsbD i = decide (i < L.signIndex) := by
  have h2 := h.totalLength_le
  simp only [totalLength] at h2
  exact getLsbD_maskTrailingOnes (by omega) i

theorem getLsbD_fpBitsMask (h : L.WellFormed) (i : Nat) :
    L.fpBitsMask.getLsbD i = decide (i < L.totalLength) :=
  getLsbD_maskTrailingOnes h.totalLength_le i

theorem getLsbD_exponentMask (h : L.WellFormed) (i : Nat) :
    L.exponentMask.getLsbD i =
      decide (L.significandLength <= i /\ i < L.signIndex) := by
  have h1 := h.signLength_eq
  have h2 := h.totalLength_le
  simp only [totalLength] at h2
  simp only [exponentMask, BitVec.getLsbD_shiftLeft,
    getLsbD_maskTrailingOnes (show L.exponentLength <= L.storageLength by omega)]
  bool_omega

theorem getLsbD_signMask (h : L.WellFormed) (i : Nat) :
    L.signMask.getLsbD i = decide (i = L.signIndex) := by
  have h1 := h.signLength_eq
  have h2 := h.totalLength_le
  simp only [totalLength] at h2
  simp only [signMask, BitVec.getLsbD_shiftLeft,
    getLsbD_maskTrailingOnes (show L.signLength <= L.storageLength by omega)]
  bool_omega

/-- The three field masks cover exactly the bits of the format. -/
theorem masks_cover (h : L.WellFormed) :
    L.significandMask ||| L.exponentMask ||| L.signMask = L.fpBitsMask := by
  apply BitVec.eq_of_getLsbD_eq
  intro i _
  have h1 := h.signLength_eq
  simp only [BitVec.getLsbD_or, getLsbD_significandMask h, getLsbD_exponentMask h,
    getLsbD_signMask h, getLsbD_fpBitsMask h]
  bool_omega

theorem significandMask_and_exponentMask (h : L.WellFormed) :
    L.significandMask &&& L.exponentMask = 0#L.storageLength := by
  apply BitVec.eq_of_getLsbD_eq
  intro i _
  simp only [BitVec.getLsbD_and, getLsbD_significandMask h, getLsbD_exponentMask h,
    BitVec.getLsbD_zero]
  bool_omega

theorem significandMask_and_signMask (h : L.WellFormed) :
    L.significandMask &&& L.signMask = 0#L.storageLength := by
  apply BitVec.eq_of_getLsbD_eq
  intro i _
  simp only [BitVec.getLsbD_and, getLsbD_significandMask h, getLsbD_signMask h,
    BitVec.getLsbD_zero]
  bool_omega

theorem exponentMask_and_signMask (h : L.WellFormed) :
    L.exponentMask &&& L.signMask = 0#L.storageLength := by
  apply BitVec.eq_of_getLsbD_eq
  intro i _
  simp only [BitVec.getLsbD_and, getLsbD_exponentMask h, getLsbD_signMask h,
    BitVec.getLsbD_zero]
  bool_omega

/-- `exponent_significand_mask` selects the exponent and significand fields and nothing else. -/
theorem exponentSignificandMask_eq (h : L.WellFormed) :
    L.exponentSignificandMask = L.exponentMask ||| L.significandMask := by
  apply BitVec.eq_of_getLsbD_eq
  intro i _
  simp only [BitVec.getLsbD_or, getLsbD_exponentSignificandMask h, getLsbD_exponentMask h,
    getLsbD_significandMask h]
  bool_omega

end Layout

end CCMath.FP
