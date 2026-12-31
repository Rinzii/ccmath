/-
Copyright (c) Ian Pike
Copyright (c) CCMath contributors
SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
-/
import CCMath.FP.Rep

namespace CCMath.FP

/-- The exponent weights the *least* significant bit. The mantissa is unsigned even for negative values. -/
structure DyadicFloat (w : Nat) where
  negative : Bool
  exponent : Int
  mantissa : BitVec w
  deriving DecidableEq, Repr

namespace DyadicFloat

variable {w : Nat}

def value (x : DyadicFloat w) : Rat :=
  (if x.negative then -1 else 1) * ((x.mantissa.toNat : Rat) * (2 : Rat) ^ x.exponent)

def zero (negative : Bool := false) (exponent : Int := 0) : DyadicFloat w :=
  .mk negative exponent 0

@[simp] theorem value_zero (s : Bool) (e : Int) : (zero (w := w) s e).value = 0 := by
  simp [zero, value]

/-- Unsigned `UInt<w>` shifts are fixed-width; a shifted-out bit cannot be recovered by changing the exponent. -/
def shiftLeft (x : DyadicFloat w) (k : Nat) : DyadicFloat w :=
  if k < w then .mk x.negative (x.exponent - k) (x.mantissa <<< k) else zero x.negative

def shiftRight (x : DyadicFloat w) (k : Nat) : DyadicFloat w :=
  if k < w then .mk x.negative (x.exponent + k) (x.mantissa >>> k) else zero x.negative

/-- `normalize` does not reset the exponent of a signed zero. -/
def normalize (x : DyadicFloat w) : DyadicFloat w :=
  if x.mantissa = 0 then x else
    let k := x.mantissa.clz.toNat
    .mk x.negative (x.exponent - k) (x.mantissa <<< k)

/-- Top bit set for nonzero inputs. -/
def Normalized (x : DyadicFloat w) : Prop :=
  x.mantissa = 0 \/ 2 ^ (w - 1) <= x.mantissa.toNat

/-- Defined-execution interface for a target with 32-bit `int` (verified in the C++ replay).
`w` must separately be an instantiable `UInt` width on that target. -/
def fitsInt (e : Int) : Bool := decide (-2147483648 <= e /\ e <= 2147483647)

def normalize? (x : DyadicFloat w) : Option (DyadicFloat w) :=
  if 0 < w && fitsInt w && fitsInt x.exponent && fitsInt x.normalize.exponent then some x.normalize else none

/-- `k` is an `unsigned`. A short shift additionally casts it to `int` and updates the exponent. -/
private def checkedShift (x : DyadicFloat w) (k : Nat) (y : DyadicFloat w) : Option (DyadicFloat w) :=
  if 0 < w && fitsInt w && k < 2 ^ 32 && fitsInt x.exponent && fitsInt y.exponent then some y else none

def shiftLeft? (x : DyadicFloat w) (k : Nat) := checkedShift x k (x.shiftLeft k)
def shiftRight? (x : DyadicFloat w) (k : Nat) := checkedShift x k (x.shiftRight k)

@[simp] theorem normalize_zero (s : Bool) (e : Int) : (zero (w := w) s e).normalize = zero s e := by
  simp [zero, normalize]

@[simp] theorem normalize_sign (x : DyadicFloat w) : x.normalize.negative = x.negative := by
  simp only [normalize]; split <;> rfl

theorem shiftLeft_large (x : DyadicFloat w) (k : Nat) (hk : w <= k) : x.shiftLeft k = zero x.negative := by
  simp [shiftLeft, Nat.not_lt.mpr hk]

theorem shiftRight_large (x : DyadicFloat w) (k : Nat) (hk : w <= k) : x.shiftRight k = zero x.negative := by
  simp [shiftRight, Nat.not_lt.mpr hk]

private theorem scale_left (m k : Nat) (e : Int) :
    ((m * 2 ^ k : Nat) : Rat) * (2 : Rat) ^ (e - k) = (m : Rat) * (2 : Rat) ^ e := by
  rw [Rat.natCast_mul, Rat.natCast_pow, Rat.mul_assoc]
  change (m : Rat) * ((2 : Rat) ^ (k : Int) * 2 ^ (e - k)) = _
  rw [<- Rat.zpow_add (by decide : Ne (2 : Rat) 0), show (k : Int) + (e - k) = e by omega]

theorem value_shiftLeft (x : DyadicFloat w) (k : Nat) (hk : k < w)
    (hlossless : x.mantissa.toNat * 2 ^ k < 2 ^ w) : (x.shiftLeft k).value = x.value := by
  simp only [shiftLeft, hk, ite_true, value, BitVec.toNat_shiftLeft, Nat.shiftLeft_eq,
    Nat.mod_eq_of_lt hlossless, scale_left]

theorem value_shiftRight (x : DyadicFloat w) (k : Nat) (hk : k < w)
    (hlossless : Dvd.dvd (2 ^ k) x.mantissa.toNat) : (x.shiftRight k).value = x.value := by
  simp only [shiftRight, hk, ite_true, value, BitVec.toNat_ushiftRight, Nat.shiftRight_eq_div_pow]
  congr 1
  have h := scale_left (x.mantissa.toNat / 2 ^ k) k (x.exponent + k)
  rw [Nat.div_mul_cancel hlossless, show x.exponent + (k : Int) - k = x.exponent by omega] at h
  exact h.symm

private theorem clz_lt (m : BitVec w) (hm : Ne m 0) : m.clz.toNat < w := by
  have h := BitVec.clz_lt_iff_ne_zero.mpr hm
  change m.clz.toNat < (BitVec.ofNat w w).toNat at h
  simpa [Nat.mod_eq_of_lt (Nat.lt_two_pow_self : w < 2 ^ w)] using h

private theorem clz_no_loss (m : BitVec w) (hm : Ne m 0) : m.toNat * 2 ^ m.clz.toNat < 2 ^ w := by
  have hk := clz_lt m hm
  have hup := Nat.mul_lt_mul_of_pos_right (BitVec.toNat_lt_two_pow_sub_clz (x := m)) (Nat.two_pow_pos m.clz.toNat)
  rwa [<- Nat.pow_add, Nat.sub_add_cancel (Nat.le_of_lt hk)] at hup

/-- The shift chosen by `countl_zero` loses no bits. No normalized-input assumption is needed. -/
theorem value_normalize (x : DyadicFloat w) : x.normalize.value = x.value := by
  by_cases hm : x.mantissa = 0
  . simp [normalize, hm]
  . have hk := clz_lt x.mantissa hm
    have heq : x.normalize = x.shiftLeft x.mantissa.clz.toNat := by
      simp only [normalize, hm, reduceIte, shiftLeft, hk]
    rw [heq]
    exact value_shiftLeft x _ hk (clz_no_loss _ hm)

theorem normalized_normalize (x : DyadicFloat w) : x.normalize.Normalized := by
  by_cases hm : x.mantissa = 0
  . left; simp [normalize, hm]
  . right
    have hk := clz_lt x.mantissa hm
    have h := Nat.mul_le_mul_right (2 ^ x.mantissa.clz.toNat)
      (BitVec.two_pow_sub_clz_le_toNat_of_ne_zero (by omega) hm)
    rw [<- Nat.pow_add, Nat.sub_add_cancel (by omega : x.mantissa.clz.toNat <= w - 1)] at h
    simpa only [normalize, hm, reduceIte, BitVec.toNat_shiftLeft, Nat.shiftLeft_eq,
      Nat.mod_eq_of_lt (clz_no_loss _ hm)] using h

theorem normalize_spec {x y : DyadicFloat w} (h : x.normalize? = some y) :
    y.value = x.value /\ y.negative = x.negative /\ y.Normalized := by
  unfold normalize? at h
  split at h
  . cases h; exact And.intro (value_normalize _) (And.intro (normalize_sign _) (normalized_normalize _))
  . contradiction

/-! ## The finite binary interchange constructor

`FPBits::get_explicit_exponent()` uses exponent zero for an encoded zero, *not* the
subnormal exponent. The rational value agrees with `decode` but the stored exponents differ.
This interface does not interpret x87 encodings, infinities or NaNs as dyadics.
-/

def explicitExponent (L : Layout) (E T : Nat) : Int :=
  if E = 0 /\ T = 0 then 0 else if E = 0 then 1 - L.exponentBias else (E : Int) - L.exponentBias

def explicitMantissa (L : Layout) (E T : Nat) : Nat :=
  if E = 0 then T else 2 ^ L.significandLength ||| T

def fromFields (w : Nat) (L : Layout) (bits : BitVec L.storageLength) : DyadicFloat w :=
  let f := fields L bits
  let E := f.biasedExponent.toNat
  let T := f.significand.toNat
  .mk (Rep.isNeg L bits) (explicitExponent L E T - L.fractionLength) (BitVec.ofNat w (explicitMantissa L E T))

/-- The final `normalize()` in `DyadicFloat(T)`. For the C++ domain use `importFinite?`.
The header itself does **not** reject infinity and NaN. -/
def ofFPBits (w : Nat) (L : Layout) (bits : BitVec L.storageLength) : DyadicFloat w :=
  (fromFields w L bits).normalize

def importFinite? (w : Nat) (L : Layout) (bits : BitVec L.storageLength) : Option (DyadicFloat w) :=
  if L.WellFormed /\ 1 < L.exponentLength /\ L.exponentLength <= 15 /\ L.fractionLength = L.significandLength /\
     L.fractionLength < w /\ (fields L bits).biasedExponent.toNat < 2 ^ L.exponentLength - 1 then
    (fromFields w L bits).normalize?
  else none

private theorem explicitMantissa_lt (L : Layout) {E T : Nat} (hT : T < 2 ^ L.significandLength)
    (hw : L.significandLength < w) : explicitMantissa L E T < 2 ^ w := by
  have hpow := Nat.pow_le_pow_right (by decide : 0 < 2) (show L.significandLength + 1 <= w by omega)
  rw [Nat.pow_succ] at hpow
  simp only [explicitMantissa, Nat.or_comm (2 ^ L.significandLength) T, Nat.or_two_pow_eq_add_of_lt hT]
  split <;> omega

theorem value_ofFPBits (L : Layout) (bits : BitVec L.storageLength) (hl : L.WellFormed)
    (hi : L.fractionLength = L.significandLength) (hw : L.fractionLength < w)
    (hf : (fields L bits).biasedExponent.toNat < 2 ^ L.exponentLength - 1) :
    some (ofFPBits w L bits).value = (decode L bits).value := by
  let f := fields L bits
  let E := f.biasedExponent.toNat
  let T := f.significand.toNat
  have hT : T < 2 ^ L.significandLength := f.significand.isLt
  have hm := explicitMantissa_lt (E := E) L hT (by rwa [<- hi])
  have hn : Ne E (2 ^ L.exponentLength - 1) := Nat.ne_of_lt hf
  rw [ofFPBits, value_normalize]
  change some ((if Rep.isNeg L bits then -1 else 1) *
    ((((BitVec.ofNat w (explicitMantissa L E T)).toNat : Nat) : Rat) * 2 ^ (explicitExponent L E T - L.fractionLength))) =
    (Datum.mk f.sign (interchangeMagnitude L E T)).value
  rw [Rep.isNeg_eq_sign hl, BitVec.toNat_ofNat, Nat.mod_eq_of_lt hm, hi]
  simp only [interchangeMagnitude, hn, reduceIte]
  by_cases hE : E = 0
  . by_cases ht : T = 0
    . simp [explicitExponent, explicitMantissa, hE, ht, Datum.value]
    . simp [explicitExponent, explicitMantissa, hE, ht, Datum.value, f]
  . simp [explicitExponent, explicitMantissa, hE, Datum.value, f,
      Nat.or_comm (2 ^ L.significandLength) T, Nat.or_two_pow_eq_add_of_lt hT, Nat.add_comm T]

theorem importFinite_spec (L : Layout) (bits : BitVec L.storageLength) {y : DyadicFloat w}
    (h : importFinite? w L bits = some y) :
    (decode L bits).value = some y.value /\ y.negative = (fields L bits).sign /\ y.Normalized := by
  unfold importFinite? at h
  split at h
  . next ok =>
    let .intro hl (.intro _ (.intro _ (.intro hi (.intro hw hf)))) := ok
    let .intro hv (.intro hs hnorm) := normalize_spec h
    rw [hv, hs]
    exact And.intro ((value_ofFPBits L bits hl hi hw hf).symm.trans (congrArg some (value_normalize _))) (And.intro (Rep.isNeg_eq_sign hl bits) hnorm)
  . contradiction

/-- For the 128-bit accumulator, *every* finite binary64 input passes the signed `int` guards. -/
theorem importFinite_binary64 (bits : BitVec 64)
    (hf : (fields Layout.binary64 bits).biasedExponent.toNat < 2047) :
    importFinite? 128 Layout.binary64 bits = some (ofFPBits 128 Layout.binary64 bits) := by
  let x := fromFields 128 Layout.binary64 bits
  have he : -1074 <= x.exponent /\ x.exponent <= 971 := by
    change -1074 <= explicitExponent _ _ _ - 52 /\ explicitExponent _ _ _ - 52 <= 971
    unfold explicitExponent
    have hb : Layout.binary64.exponentBias = 1023 := by decide
    rw [hb]; split <;> (try split) <;> omega
  have he' : -1201 <= x.normalize.exponent /\ x.normalize.exponent <= 971 := by
    unfold normalize; split
    . omega
    . next hm => have hk := clz_lt x.mantissa hm; dsimp; omega
  have hr : fitsInt x.exponent = true := decide_eq_true (by omega)
  have hr' : fitsInt x.normalize.exponent = true := decide_eq_true (by omega)
  have hg : Layout.binary64.WellFormed /\ 1 < Layout.binary64.exponentLength /\
      Layout.binary64.exponentLength <= 15 /\ Layout.binary64.fractionLength = Layout.binary64.significandLength /\
      Layout.binary64.fractionLength < 128 /\ (fields Layout.binary64 bits).biasedExponent.toNat < 2 ^ Layout.binary64.exponentLength - 1 :=
    by
    refine And.intro Layout.binary64_wellFormed ?_
    exact And.intro (by decide) (And.intro (by decide) (And.intro rfl (And.intro (by decide) hf)))
  simp only [importFinite?, hg]
  change x.normalize? = some x.normalize
  simp [normalize?, hr, hr', show fitsInt 128 = true by decide]

/-! ## `as_mantissa_type` (truncation, not `as_mantissa_type_rounded`)

The integer is encoded modulo `2^w`. A shift of at least `w` leaves no mantissa bits.
-/

def asMantissa? (x : DyadicFloat w) : Option (BitVec w) :=
  if !(fitsInt x.exponent) then none else if x.mantissa = 0 then some 0 else
    if x.exponent.natAbs < w then
      let m := if x.exponent > 0 then x.mantissa <<< x.exponent.natAbs else x.mantissa >>> x.exponent.natAbs
      some (if x.negative then ~~~m + 1 else m)
    else some 0

def truncatedInt (x : DyadicFloat w) : Int :=
  let m : Nat := if x.exponent > 0 then x.mantissa.toNat * 2 ^ x.exponent.natAbs
                 else x.mantissa.toNat / 2 ^ x.exponent.natAbs
  if x.negative then -(m : Int) else (m : Int)

theorem asMantissa_spec (x : DyadicFloat w) {r : BitVec w} (hr : x.asMantissa? = some r) :
    r = BitVec.ofInt w x.truncatedInt := by
  unfold asMantissa? at hr
  split at hr
  . contradiction
  . split at hr
    . next hzero => cases hr; simp [truncatedInt, hzero]
    . split at hr
      . cases hr
        unfold truncatedInt
        by_cases he : 0 < x.exponent
        . have hm : x.mantissa <<< x.exponent.natAbs = BitVec.ofNat w (x.mantissa.toNat * 2 ^ x.exponent.natAbs) := by
            apply BitVec.eq_of_toNat_eq; simp [Nat.shiftLeft_eq]
          cases x.negative <;> simp only [he, reduceIte, hm, Bool.false_eq_true, BitVec.ofInt_neg,
            BitVec.ofInt_natCast]
          exact (BitVec.neg_eq_not_add _).symm
        . have hm : x.mantissa >>> x.exponent.natAbs = BitVec.ofNat w (x.mantissa.toNat / 2 ^ x.exponent.natAbs) := by
            apply BitVec.eq_of_toNat_eq
            rw [BitVec.toNat_ofNat, <- Nat.shiftRight_eq_div_pow, <- BitVec.toNat_ushiftRight, Nat.mod_eq_of_lt (BitVec.isLt _)]
          cases x.negative <;> simp only [he, reduceIte, hm, Bool.false_eq_true, BitVec.ofInt_neg,
            BitVec.ofInt_natCast]
          exact (BitVec.neg_eq_not_add _).symm
      . next hk =>
        cases hr
        have hw : w <= x.exponent.natAbs := Nat.le_of_not_gt hk
        by_cases he : 0 < x.exponent
        . have hz := BitVec.shiftLeft_eq_zero (x := x.mantissa) hw
          have hm : BitVec.ofNat w (x.mantissa.toNat * 2 ^ x.exponent.natAbs) = 0 := by
            apply BitVec.eq_of_toNat_eq
            simpa [Nat.shiftLeft_eq] using congrArg BitVec.toNat hz
          unfold truncatedInt
          cases x.negative <;> simp only [he, reduceIte, Bool.false_eq_true, BitVec.ofInt_neg, BitVec.ofInt_natCast, hm]
          exact (BitVec.neg_zero w).symm
        . have hm := Nat.div_eq_of_lt (Nat.lt_of_lt_of_le x.mantissa.isLt (Nat.pow_le_pow_right (by decide) hw))
          simp [truncatedInt, he, hm]

/-! Kernel counterparts of the production-header witnesses. -/

theorem component_witness :
    (.mk true 5 3#64 : DyadicFloat 64).normalize? = some (.mk true (-57) 0xc000000000000000#64) /\
    (.mk true (-2147483648) 1#64 : DyadicFloat 64).normalize? = none := by decide +kernel

theorem shift_witness :
    (.mk true 5 3#64 : DyadicFloat 64).shiftRight? 1 = some (.mk true 6 1#64) /\
    (.mk true (-57) 0x8000000000000000#64 : DyadicFloat 64).shiftLeft? 1 = some (zero true (-58)) /\
    (.mk true 5 3#64 : DyadicFloat 64).shiftRight? 64 = some (zero true) /\
    (.mk true 2147483647 3#64 : DyadicFloat 64).shiftRight? 1 = none := by decide +kernel

theorem binary64_import_witness :
    importFinite? 128 Layout.binary64 0x8000000000000000#64 = some (zero true (-52)) /\
    importFinite? 128 Layout.binary64 0x8000000000000001#64 = some (.mk true (-1201) (1#128 <<< 127)) /\
    importFinite? 128 Layout.binary64 0x7fefffffffffffff#64 = some (.mk false 896 (0xfffffffffffff800#128 <<< 64)) /\
    importFinite? 128 Layout.binary64 0x7ff0000000000000#64 = none := by decide +kernel

theorem integer_witness :
    (.mk true (-1) 7#64 : DyadicFloat 64).asMantissa? = some (-3#64) /\
    (.mk false 2 0xc000000000000003#64 : DyadicFloat 64).asMantissa? = some 12 /\
    (.mk false (-128) (1#128 <<< 127) : DyadicFloat 128).asMantissa? = some 0 /\
    (.mk true (-129) (1#128 <<< 127) : DyadicFloat 128).asMantissa? = some 0 /\
    (.mk false 128 (1#128 <<< 127) : DyadicFloat 128).asMantissa? = some 0 := by decide +kernel

end DyadicFloat
end CCMath.FP
