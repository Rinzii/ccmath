/-
Copyright (c) Ian Pike
Copyright (c) CCMath contributors

CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
See LICENSE for more information.

SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
-/
import CCMath.FP.Layout

/-!
# Fields and denoted values of a floating-point encoding

`fields` splits a storage word into the sign, biased exponent, and significand fields of
IEEE 754-2019 section 3.4. `decode` maps the fields of a binary interchange format to the datum
they denote, and `decodeX87` does the same for the x87 double extended format.

The reference value of a finite datum is the rational number `Datum.value`. Infinities and NaNs
have no reference value.
-/

namespace CCMath.FP

/--
The sign `S`, biased exponent `E`, and significand field `T` of an encoding. In the x87 double
extended format `T` holds the explicit integer bit above the fraction.
-/
structure Fields (L : Layout) where
  sign : Bool
  biasedExponent : BitVec L.exponentLength
  significand : BitVec L.significandLength
  deriving DecidableEq

/-- The fields of a storage word. Bits at and above `L.totalLength` take no part. -/
def fields (L : Layout) (bits : BitVec L.storageLength) : Fields L :=
  { sign := bits.getLsbD L.signIndex
    biasedExponent := bits.extractLsb' L.significandLength L.exponentLength
    significand := bits.extractLsb' 0 L.significandLength }

variable {L : Layout}

/-- Storage words with equal fields agree on every bit below `L.totalLength`. -/
theorem getLsbD_eq_of_fields_eq (h : L.WellFormed) {a b : BitVec L.storageLength}
    (hab : fields L a = fields L b) {i : Nat} (hi : i < L.totalLength) :
    a.getLsbD i = b.getLsbD i := by
  have h1 := h.signLength_eq
  have hs := congrArg Fields.sign hab
  have he := congrArg Fields.biasedExponent hab
  have ht := congrArg Fields.significand hab
  simp only [fields] at hs he ht
  simp only [Layout.totalLength] at hi
  by_cases hlo : i < L.significandLength
  . have hbit := congrArg (fun v => v.getLsbD i) ht
    simpa [BitVec.getLsbD_extractLsb', hlo] using hbit
  . by_cases hmid : i < L.signIndex
    . have hbit := congrArg (fun v => v.getLsbD (i - L.significandLength)) he
      simp only [Layout.signIndex] at hmid
      have hlt : i - L.significandLength < L.exponentLength := by omega
      have hadd : L.significandLength + (i - L.significandLength) = i := by omega
      simpa [BitVec.getLsbD_extractLsb', hlt, hadd] using hbit
    . have hidx : i = L.signIndex := by
        simp only [Layout.signIndex] at hmid |-
        omega
      rw [hidx]
      exact hs

/-- A finite magnitude `m * 2 ^ e`, an infinity, a NaN with its payload, or an x87 encoding
outside the supported classes. -/
inductive Magnitude where
  | finite (m : Nat) (e : Int)
  | infinite
  | nan (payload : Nat)
  | unsupported
  deriving DecidableEq, Repr

/-- A floating-point datum: a sign bit and a magnitude. -/
structure Datum where
  negative : Bool
  magnitude : Magnitude
  deriving DecidableEq, Repr

namespace Datum

/-- The real number `(-1) ^ s * m * 2 ^ e` denoted by a finite datum. -/
def value : Datum -> Option Rat
  | .mk s (.finite m e) => some ((if s then -1 else 1) * ((m : Rat) * (2 : Rat) ^ e))
  | _ => none

/-- IEEE 754-2019 section 5.5.1 `abs`: the same datum with sign bit 0. -/
def abs (d : Datum) : Datum :=
  { d with negative := false }

theorem magnitude_value_nonneg (m : Nat) (e : Int) : (0 : Rat) <= (m : Rat) * (2 : Rat) ^ e :=
  Rat.mul_nonneg Rat.natCast_nonneg (Rat.le_of_lt (Rat.zpow_pos (by decide)))

/-- `abs` on data is the absolute value on denoted real numbers. -/
theorem value_abs (d : Datum) : d.abs.value = d.value.map Rat.abs := by
  cases d
  rename_i s mag
  cases mag with
  | finite m e =>
    have hnn := magnitude_value_nonneg m e
    cases s
    . simp [value, abs, Rat.abs_of_nonneg hnn]
    . simp only [value, abs, Option.map_some, Option.some.injEq, Bool.false_eq_true, ite_false,
        ite_true, Rat.one_mul]
      rw [Rat.neg_mul, Rat.one_mul, Rat.abs_neg, Rat.abs_of_nonneg hnn]
  | infinite => rfl
  | nan p => rfl
  | unsupported => rfl

/-- The denoted value of `abs d` is not negative. -/
theorem value_abs_nonneg (d : Datum) (q : Rat) (h : d.abs.value = some q) : 0 <= q := by
  cases d
  rename_i s mag
  cases mag with
  | finite m e =>
    simp only [value, abs, Bool.false_eq_true, ite_false, Rat.one_mul, Option.some.injEq] at h
    rw [<- h]
    exact magnitude_value_nonneg m e
  | infinite => simp [value, abs] at h
  | nan p => simp [value, abs] at h
  | unsupported => simp [value, abs] at h

end Datum

/--
IEEE 754-2019 section 5.5.1 `abs` on encodings: `r` has the exponent and significand fields of
`x` and sign bit 0.
-/
def IsAbsOf (L : Layout) (x r : BitVec L.storageLength) : Prop :=
  fields L r = { fields L x with sign := false }

/--
IEEE 754-2019 section 3.4 for a binary interchange format with exponent field `E` and trailing
significand field `T`.
-/
def interchangeMagnitude (L : Layout) (E T : Nat) : Magnitude :=
  if E = 2 ^ L.exponentLength - 1 then
    if T = 0 then .infinite else .nan T
  else if E = 0 then
    .finite T (1 - L.exponentBias - L.significandLength)
  else
    .finite (2 ^ L.significandLength + T) (E - L.exponentBias - L.significandLength)

/--
The x87 double extended format, whose significand field `T` carries an explicit integer bit.
Pseudo-denormals are finite. Unnormals, pseudo-infinities, and pseudo-NaNs are unsupported.
-/
def x87Magnitude (L : Layout) (E T : Nat) : Magnitude :=
  let integerBit := T / 2 ^ L.fractionLength
  let fraction := T % 2 ^ L.fractionLength
  if E = 2 ^ L.exponentLength - 1 then
    if integerBit = 1 then
      if fraction = 0 then .infinite else .nan fraction
    else .unsupported
  else if E = 0 then
    .finite T (1 - L.exponentBias - L.fractionLength)
  else if integerBit = 1 then
    .finite T (E - L.exponentBias - L.fractionLength)
  else .unsupported

/--
The x87 encodings in which the integer bit is set exactly when the exponent field is not zero.
These are the zeros, denormals, normals, infinities, and NaNs.
-/
def x87Canonical (L : Layout) (E T : Nat) : Bool :=
  decide (T / 2 ^ L.fractionLength = 1 <-> Ne E 0)

/-- A canonical x87 encoding is never unsupported. -/
theorem x87Magnitude_ne_unsupported (L : Layout) (he : 0 < L.exponentLength) (E T : Nat)
    (h : x87Canonical L E T = true) : Ne (x87Magnitude L E T) .unsupported := by
  simp only [x87Canonical, decide_eq_true_eq] at h
  have hpow : 2 ^ 1 <= 2 ^ L.exponentLength := Nat.pow_le_pow_right (by decide) he
  simp only [x87Magnitude]
  by_cases hE : E = 0
  . have hmax : Not ((0 : Nat) = 2 ^ L.exponentLength - 1) := by omega
    simp [hE, hmax]
  . have hJ : T / 2 ^ L.fractionLength = 1 := h.mpr hE
    by_cases hmax : E = 2 ^ L.exponentLength - 1
    . by_cases hF : T % 2 ^ L.fractionLength = 0 <;> simp [hmax, hJ, hF]
    . simp [hE, hmax, hJ]

/-- The datum of a storage word, for a magnitude rule that reads `E` and `T`. -/
def decodeWith (mag : Nat -> Nat -> Magnitude) (L : Layout) (bits : BitVec L.storageLength) :
    Datum :=
  { negative := (fields L bits).sign
    magnitude := mag (fields L bits).biasedExponent.toNat (fields L bits).significand.toNat }

/-- The datum of a binary interchange encoding. -/
def decode (L : Layout) (bits : BitVec L.storageLength) : Datum :=
  decodeWith (interchangeMagnitude L) L bits

/-- The datum of an x87 double extended encoding. -/
def decodeX87 (L : Layout) (bits : BitVec L.storageLength) : Datum :=
  decodeWith (x87Magnitude L) L bits

/-! ## Checks of the decoders on standard encodings -/

section Examples

open Layout

/-- `1.0f` is `0x3F800000`. -/
theorem decode_binary32_one :
    decode binary32 0x3F800000#32 = .mk false (.finite (2 ^ 23) (-23)) := by decide +kernel

/-- `-2.0f` is `0xC0000000`. -/
theorem decode_binary32_neg_two :
    decode binary32 0xC0000000#32 = .mk true (.finite (2 ^ 23) (-22)) := by decide +kernel

/-- `0x80000001` is the negative binary32 subnormal of least magnitude, `-2 ^ (-149)`. -/
theorem decode_binary32_neg_min_subnormal :
    decode binary32 0x80000001#32 = .mk true (.finite 1 (-149)) := by decide +kernel

/-- `0xFF800000` is the binary32 negative infinity. -/
theorem decode_binary32_neg_inf :
    decode binary32 0xFF800000#32 = .mk true .infinite := by decide +kernel

/-- `0xFFC00001` is a negative quiet binary32 NaN with payload bit 0 set. -/
theorem decode_binary32_neg_nan :
    decode binary32 0xFFC00001#32 = .mk true (.nan (2 ^ 22 + 1)) := by decide +kernel

/-- `0x7FEFFFFFFFFFFFFF` is `DBL_MAX`. -/
theorem decode_binary64_max :
    decode binary64 0x7FEFFFFFFFFFFFFF#64 = .mk false (.finite (2 ^ 53 - 1) 971) := by decide +kernel

/-- `-0.0` is `0x8000000000000000`. -/
theorem decode_binary64_neg_zero :
    decode binary64 0x8000000000000000#64 = .mk true (.finite 0 (-1074)) := by decide +kernel

/-- `1.0` in binary128 has biased exponent `0x3FFF` and a zero trailing significand. -/
theorem decode_binary128_one :
    decode binary128 0x3FFF0000000000000000000000000000#128 =
      .mk false (.finite (2 ^ 112) (-112)) := by decide +kernel

/-- `-1.0L` in x87 double extended is `0xBFFF8000000000000000`. -/
theorem decodeX87_neg_one :
    decodeX87 binary80 0xBFFF8000000000000000#128 = .mk true (.finite (2 ^ 63) (-63)) := by decide +kernel

/-- An x87 unnormal, a nonzero exponent with integer bit 0, is unsupported. -/
theorem decodeX87_unnormal :
    decodeX87 binary80 0x3FFF4000000000000000#128 = .mk false .unsupported := by decide +kernel

/-- The value of `-2.0f` is the rational number `-2`. -/
theorem value_binary32_neg_two : (decode binary32 0xC0000000#32).value = some (-2) := by
  rw [decode_binary32_neg_two]
  decide +kernel

/-- The value of `0x3FC00000` is `3/2`. -/
theorem value_binary32_three_halves :
    (decode binary32 0x3FC00000#32).value = some (3 / 2) := by
  have h : decode binary32 0x3FC00000#32 = .mk false (.finite (2 ^ 23 + 2 ^ 22) (-23)) := by decide +kernel
  rw [h]
  decide +kernel

end Examples

end CCMath.FP
