/-
Copyright (c) Ian Pike
Copyright (c) CCMath contributors

CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
See LICENSE for more information.

SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
-/
import CCMath.FP.Value

/-!
# Member functions of `FPStorage` and `FPRepImpl`

Models of the member functions in `include/ccmath/__internal/support/fp/fp_bits.hpp` that the
proofs in this package use, with their specifications. Each function acts on the storage word
`bits` of the object.
-/

namespace CCMath.FP.Rep

/-- `FPStorage::sign`, with `true` standing for `Sign::NEG`. -/
def isNeg (L : Layout) (bits : BitVec L.storageLength) : Bool :=
  (bits &&& L.signMask) != 0#L.storageLength

/-- `FPRepImpl::abs`: `RetT(bits & BASE::exponent_significand_mask)`. -/
def abs (L : Layout) (bits : BitVec L.storageLength) : BitVec L.storageLength :=
  bits &&& L.exponentSignificandMask

variable {L : Layout}

/-! ## `sign` -/

/-- The `sign` observer reads the sign field. -/
theorem isNeg_eq_sign (h : L.WellFormed) (bits : BitVec L.storageLength) :
    isNeg L bits = (fields L bits).sign := by
  simp only [isNeg, fields]
  cases hs : bits.getLsbD L.signIndex
  . have h0 : bits &&& L.signMask = 0#L.storageLength := by
      apply BitVec.eq_of_getLsbD_eq
      intro i _
      simp only [BitVec.getLsbD_and, Layout.getLsbD_signMask h, BitVec.getLsbD_zero]
      by_cases hi : i = L.signIndex
      . simp [hi, hs]
      . simp [hi]
    simp [h0]
  . have hne : Ne (bits &&& L.signMask) 0#L.storageLength := by
      intro h0
      have hbit := congrArg (fun v => v.getLsbD L.signIndex) h0
      simp [Layout.getLsbD_signMask h, hs] at hbit
    simp [hne]

/-! ## `abs` on bits -/

/-- Each bit below the sign bit is kept. The sign bit and every bit above it are cleared. -/
theorem getLsbD_abs (h : L.WellFormed) (bits : BitVec L.storageLength) (i : Nat) :
    (abs L bits).getLsbD i = (decide (i < L.signIndex) && bits.getLsbD i) := by
  simp only [abs, BitVec.getLsbD_and, Layout.getLsbD_exponentSignificandMask h]
  exact Bool.and_comm _ _

/-- The result is an integer below `2 ^ L.signIndex`. -/
theorem toNat_abs_lt (h : L.WellFormed) (bits : BitVec L.storageLength) :
    (abs L bits).toNat < 2 ^ L.signIndex := by
  apply Nat.lt_pow_two_of_testBit
  intro i hi
  have hbit := getLsbD_abs h bits i
  simp only [BitVec.getLsbD] at hbit
  rw [hbit]
  simp
  omega

/-- The exponent and significand fields are kept and the sign field is 0. -/
theorem isAbsOf_abs (h : L.WellFormed) (bits : BitVec L.storageLength) :
    IsAbsOf L bits (abs L bits) := by
  have h1 := h.signLength_eq
  simp only [IsAbsOf, fields, Fields.mk.injEq]
  refine And.intro ?_ (And.intro ?_ ?_)
  . simp [getLsbD_abs h]
  . apply BitVec.eq_of_getLsbD_eq
    intro i hi
    have hlt : L.significandLength + i < L.signIndex := by
      simp only [Layout.signIndex]
      omega
    simp [BitVec.getLsbD_extractLsb', getLsbD_abs h, hlt]
  . apply BitVec.eq_of_getLsbD_eq
    intro i hi
    have hlt : i < L.signIndex := by
      simp only [Layout.signIndex]
      omega
    simp [BitVec.getLsbD_extractLsb', getLsbD_abs h, hlt]

/-- `FPStorage::sign` reports `Sign::POS` on the result. -/
theorem isNeg_abs (h : L.WellFormed) (bits : BitVec L.storageLength) :
    isNeg L (abs L bits) = false := by
  rw [isNeg_eq_sign h, isAbsOf_abs h]

/--
The result is the only storage word with the fields that IEEE 754 `abs` prescribes and with
every bit at or above `L.totalLength` clear.
-/
theorem eq_abs_iff (h : L.WellFormed) (x r : BitVec L.storageLength) :
    r = abs L x <-> IsAbsOf L x r /\ forall i, L.totalLength <= i -> r.getLsbD i = false := by
  have h1 := h.signLength_eq
  constructor
  . intro hr
    subst hr
    refine And.intro (isAbsOf_abs h x) ?_
    intro i hi
    have hge : Not (i < L.signIndex) := by
      simp only [Layout.totalLength, Layout.signIndex] at hi |-
      omega
    simp [getLsbD_abs h, hge]
  . intro hfields
    let .intro hf hpad := hfields
    have hfields : fields L r = fields L (abs L x) := by
      rw [hf, isAbsOf_abs h x]
    apply BitVec.eq_of_getLsbD_eq
    intro i _
    by_cases hi : i < L.totalLength
    . exact getLsbD_eq_of_fields_eq h hfields hi
    . have hge : Not (i < L.signIndex) := by
        simp only [Layout.totalLength, Layout.signIndex] at hi |-
        omega
      rw [hpad i (Nat.le_of_not_lt hi)]
      simp [getLsbD_abs h, hge]

/-- On a layout without padding, IEEE 754 `abs` determines the result. -/
theorem eq_abs_iff_of_unpadded (h : L.WellFormed) (hu : L.Unpadded)
    (x r : BitVec L.storageLength) : r = abs L x <-> IsAbsOf L x r := by
  rw [eq_abs_iff h]
  constructor
  . exact fun hr => hr.1
  . intro hr
    refine And.intro hr ?_
    intro i hi
    apply BitVec.getLsbD_of_ge
    simp only [Layout.Unpadded] at hu
    omega

/-! ## Algebraic properties of `abs` -/

theorem abs_abs (bits : BitVec L.storageLength) : abs L (abs L bits) = abs L bits := by
  simp [abs, BitVec.and_assoc]

/-- Flipping the sign bit of the argument does not change the result. -/
theorem abs_xor_signMask (h : L.WellFormed) (bits : BitVec L.storageLength) :
    abs L (bits ^^^ L.signMask) = abs L bits := by
  apply BitVec.eq_of_getLsbD_eq
  intro i _
  simp only [getLsbD_abs h, BitVec.getLsbD_xor, Layout.getLsbD_signMask h]
  by_cases hi : i < L.signIndex
  . have hne : Not (i = L.signIndex) := by omega
    simp [hi, hne]
  . simp [hi]

/-- The fixed points are the words whose sign bit and padding bits are clear. -/
theorem abs_eq_self_iff (h : L.WellFormed) (bits : BitVec L.storageLength) :
    abs L bits = bits <-> forall i, L.signIndex <= i -> bits.getLsbD i = false := by
  constructor
  . intro heq i hi
    have hbit := getLsbD_abs h bits i
    rw [heq] at hbit
    have hge : Not (i < L.signIndex) := by omega
    simpa [hge] using hbit
  . intro hclear
    apply BitVec.eq_of_getLsbD_eq
    intro i _
    rw [getLsbD_abs h]
    by_cases hi : i < L.signIndex
    . simp [hi]
    . simp [hi, hclear i (Nat.le_of_not_lt hi)]

/-! ## `abs` on denoted data and values -/

/-- For every magnitude rule on `E` and `T`, the datum of the result is `abs` of the datum. -/
theorem decodeWith_abs (h : L.WellFormed) (mag : Nat -> Nat -> Magnitude)
    (bits : BitVec L.storageLength) :
    decodeWith mag L (abs L bits) = (decodeWith mag L bits).abs := by
  simp only [decodeWith, Datum.abs]
  rw [isAbsOf_abs h bits]

/-- The denoted value of the result is the absolute value of the denoted value. -/
theorem value_decodeWith_abs (h : L.WellFormed) (mag : Nat -> Nat -> Magnitude)
    (bits : BitVec L.storageLength) :
    (decodeWith mag L (abs L bits)).value = (decodeWith mag L bits).value.map Rat.abs := by
  rw [decodeWith_abs h, Datum.value_abs]

end CCMath.FP.Rep
