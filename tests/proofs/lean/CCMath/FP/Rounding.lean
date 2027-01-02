/- SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception -/
namespace CCMath.FP

inductive RoundingMode where
  | nearestEven | towardZero | upward | downward
  deriving DecidableEq, Repr

namespace Rounding

/-- After truncation, keep an exact result, keep an inexact magnitude, or increment it. -/
inductive Direction where
  | exact | keep | increment
  deriving DecidableEq, Repr

/-- Shift the discarded bits to the high end of the fixed-width mantissa. -/
private def lowZero {w : Nat} (v : BitVec w) (k : Nat) : Bool :=
  if k < w then (v <<< (w-k)) == 0 else v == 0

private theorem lowZero_eq {w : Nat} (v : BitVec w) (k : Nat) :
    lowZero v k = decide (v.toNat % 2^k = 0) := by
  unfold lowZero
  split
  next h =>
    apply Bool.eq_iff_iff.mpr
    simp only [beq_iff_eq, decide_eq_true_eq, <- BitVec.toNat_inj, BitVec.toNat_shiftLeft, Nat.shiftLeft_eq]
    have hw : 2^w = 2^k * 2^(w-k) := by rw [<- Nat.pow_add]; congr 1; omega
    rw [hw, Nat.mul_mod_mul_right]
    change v.toNat % 2^k * 2^(w-k) = 0 <-> _
    rw [Nat.mul_eq_zero]; have := Nat.two_pow_pos (w-k); omega
  next h =>
    have hv := v.isLt
    have hp : 2^w <= 2^k := Nat.pow_le_pow_right (by decide) (by omega)
    rw [Nat.mod_eq_of_lt (by omega)]
    apply Bool.eq_iff_iff.mpr
    simp [<- BitVec.toNat_inj]

/-- `types::rounding_direction`, with `negative = true` for `Sign::NEG`. -/
def direction {w : Nat} (v : BitVec w) (k : Nat) (negative : Bool) (mode : RoundingMode) : Direction :=
  if k = 0 || lowZero v k then .exact else
    match mode with
    | .nearestEven =>
      if k <= w && v.getLsbD (k-1) && ((k < w && v.getLsbD k) || !lowZero v (k-1)) then .increment else .keep
    | .towardZero => .keep
    | .upward => if negative then .keep else .increment
    | .downward => if negative then .increment else .keep

/-- Compare the discarded remainder with half the divisor. A tie goes to the even quotient. -/
def reference (n k : Nat) (negative : Bool) (mode : RoundingMode) : Direction :=
  let q := n / 2^k
  let r := n % 2^k
  if r = 0 then .exact else
    match mode with
    | .nearestEven => if 2*r > 2^k \/ (2*r = 2^k /\ q%2 = 1) then .increment else .keep
    | .towardZero => .keep
    | .upward => if negative then .keep else .increment
    | .downward => if negative then .increment else .keep

private theorem roundBits (n j : Nat) :
    (n.testBit j = true /\ (n.testBit (j+1) = true \/ Ne (n % 2^j) 0)) <->
    (2*(n % 2^(j+1)) > 2^(j+1) \/ (2*(n % 2^(j+1)) = 2^(j+1) /\ n / 2^(j+1) % 2 = 1)) := by
  simp only [Nat.testBit_eq_decide_div_mod_eq, decide_eq_true_eq]
  rw [Nat.pow_succ]
  let p := 2^j
  let r := n % (p*2)
  have hp : 0 < p := Nat.two_pow_pos _
  have hs : r % p = n % p := Nat.mod_mul_right_mod n p 2
  have hd : r / p = n / p % 2 := Nat.mod_mul_right_div_self n p 2
  have hdecomp := Nat.mod_add_div r p
  have hlt := Nat.mod_lt r hp
  have hb : n/p%2 < 2 := Nat.mod_lt _ (by decide)

  change (n / p % 2 = 1 /\ (n / (p*2) % 2 = 1 \/ Ne (n % p) 0)) <-> (2*r > p*2 \/ (2*r = p*2 /\ n / (p*2) % 2 = 1))
  by_cases h : r/p = 0
  . rw [h, Nat.mul_zero] at hdecomp; omega
  . have h1 : r/p = 1 := by omega
    rw [h1, Nat.mul_one] at hdecomp; omega

/-- All mantissas and shift counts, including shifts that discard the entire word. -/
theorem direction_eq_reference {w : Nat} (v : BitVec w) (k : Nat) (neg : Bool) (mode : RoundingMode) :
    direction v k neg mode = reference v.toNat k neg mode := by
  cases k with
  | zero => simp [direction, reference, Nat.mod_one]
  | succ j =>
    simp only [direction, reference, lowZero_eq, Nat.succ_ne_zero, decide_false, Bool.false_or, decide_eq_true_eq]
    split <;> rename_i h
    . rfl
    . cases mode <;> try rfl
      simp only [Nat.succ_sub_one, Bool.and_eq_true, Bool.or_eq_true, Bool.not_eq_true', decide_eq_true_eq, decide_eq_false_iff_not]
      have hbit (i : Nat) : (i < w /\ v.getLsbD i = true) <-> v.toNat.testBit i = true := by
        by_cases hi : i < w
        . simp [hi, BitVec.getLsbD]
        . change (i < w /\ v.getLsbD i = true) <-> v.getLsbD i = true
          simp [hi, BitVec.getLsbD_of_ge v i (by omega)]
      simp only [Nat.succ_le_iff, hbit, roundBits]

end Rounding
end CCMath.FP
