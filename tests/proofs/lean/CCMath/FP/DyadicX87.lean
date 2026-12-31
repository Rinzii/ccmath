/-
Copyright (c) Ian Pike
Copyright (c) CCMath contributors
SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
-/
import CCMath.FP.DyadicFloat

namespace CCMath.FP.DyadicFloat

/-- `FPRepSem<eBinary80>::get_explicit_mantissa()` returns the entire significand, including
its stored integer bit. Work with canonical encodings; ABI loads can change noncanonical ones. -/
def x87FromFields (w : Nat) (L : Layout) (bits : BitVec L.storageLength) : DyadicFloat w :=
  let f := fields L bits
  .mk (Rep.isNeg L bits) (explicitExponent L f.biasedExponent.toNat f.significand.toNat - L.fractionLength)
    (BitVec.ofNat w f.significand.toNat)

def importX87? (w : Nat) (L : Layout) (bits : BitVec L.storageLength) : Option (DyadicFloat w) :=
  let f := fields L bits
  if L.WellFormed /\ L.exponentLength = 15 /\ L.significandLength = 64 /\ L.fractionLength = 63 /\
     L.fractionLength < w /\ f.biasedExponent.toNat < 2 ^ L.exponentLength - 1 /\
     x87Canonical L f.biasedExponent.toNat f.significand.toNat then (x87FromFields w L bits).normalize?
  else none

theorem importX87_spec {w : Nat} (L : Layout) (bits : BitVec L.storageLength) {y : DyadicFloat w}
    (h : importX87? w L bits = some y) :
    (decodeX87 L bits).value = some y.value /\ y.negative = (fields L bits).sign /\ y.Normalized := by
  unfold importX87? at h; dsimp only at h
  split at h
  . next ok =>
    let .intro hl (.intro _ (.intro hs (.intro hf (.intro hw (.intro he hc))))) := ok
    let .intro hv (.intro hsign hnorm) := normalize_spec h
    rw [hv, hsign]
    refine And.intro ?_ (And.intro (Rep.isNeg_eq_sign hl bits) hnorm)
    let f := fields L bits
    let E := f.biasedExponent.toNat
    let T := f.significand.toNat
    have ht : T < 2 ^ w := Nat.lt_of_lt_of_le f.significand.isLt (Nat.pow_le_pow_right (by decide) (by omega))
    have hn : Ne E (2 ^ L.exponentLength - 1) := Nat.ne_of_lt he
    have hbit : T / 2 ^ L.fractionLength = 1 <-> Ne E 0 := of_decide_eq_true hc
    change (Datum.mk f.sign (x87Magnitude L E T)).value = some ((if Rep.isNeg L bits then -1 else 1) *
      ((((BitVec.ofNat w T).toNat : Nat) : Rat) * 2 ^ (explicitExponent L E T - L.fractionLength)))
    rw [Rep.isNeg_eq_sign hl, BitVec.toNat_ofNat, Nat.mod_eq_of_lt ht]
    simp only [x87Magnitude, hn, reduceIte]
    by_cases hE : E = 0
    . by_cases hT : T = 0
      . simp [hE, hT, explicitExponent, Datum.value]
      . simp [hE, hT, explicitExponent, Datum.value, f]
    . simp [hE, hbit.mpr hE, explicitExponent, Datum.value, f]
  . contradiction

theorem canonical_x87_witness :
    importX87? 128 Layout.binary80 1#128 = some (.mk false (-16572) (1#128 <<< 127)) /\
    importX87? 128 Layout.binary80 0x80000000000000000000#128 = some (zero true (-63)) /\
    importX87? 128 Layout.binary80 0x3FFF4000000000000000#128 = none := by decide +kernel

end CCMath.FP.DyadicFloat
