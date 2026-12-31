/-
Copyright (c) Ian Pike
Copyright (c) CCMath contributors

CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
See LICENSE for more information.

SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
-/

namespace CCMath.Math.Power.Pow

open Lean.Grind

attribute [local instance] Semiring.natCast

private theorem power_of_power {S : Type} [Semiring S] (a : S) (n m : Nat) : (a^n)^m = a^(n*m) := by
  induction m with
  | zero => simp only [Nat.mul_zero, Semiring.pow_zero]
  | succ m ih => rw [Semiring.pow_succ, ih, Nat.mul_succ, Semiring.pow_add]

variable {R : Type} [Field R] [LE R] [LT R] [Std.LawfulOrderLT R] [Std.IsLinearOrder R] [OrderedRing R]

/-- The nonnegative root r of r^(2^k) = x^m represents x^(m/2^k). -/
def IsDyadicPower (x : R) (m k : Nat) (r : R) : Prop :=
  0 <= x /\ 0 <= r /\ r^(2^k : Nat) = x^m

private theorem nonneg_pow (a : R) (ha : 0 <= a) (n : Nat) : 0 <= a^n := by
  induction n with
  | zero => rw [Semiring.pow_zero]; grind
  | succ n ih => rw [Semiring.pow_succ]; exact OrderedRing.mul_nonneg ih ha

private theorem square_inj_nonneg (a b : R) (ha : 0 <= a) (hb : 0 <= b) (h : a^2 = b^2) : a = b := by
  have hz : (a-b)*(a+b) = 0 := by grind
  rcases Field.of_mul_eq_zero hz with left | right <;> grind

private theorem pow_two_pow_inj (a b : R) (ha : 0 <= a) (hb : 0 <= b) (k : Nat)
    (h : a^(2^k : Nat) = b^(2^k : Nat)) : a = b := by
  induction k with
  | zero => simpa only [Nat.pow_zero, Semiring.pow_one] using h
  | succ k ih =>
    rw [Nat.pow_succ, Nat.mul_two, Semiring.pow_add, Semiring.pow_add] at h
    apply ih
    apply square_inj_nonneg _ _ (nonneg_pow a ha _) (nonneg_pow b hb _)
    simpa only [Semiring.pow_two] using h

theorem dyadic_power_unique {x a b : R} {m k : Nat}
    (ha : IsDyadicPower x m k a) (hb : IsDyadicPower x m k b) : a = b :=
  pow_two_pow_inj a b ha.2.1 hb.2.1 k (ha.2.2.trans hb.2.2.symm)

private theorem pow_two_pow_le {a b : R} (ha : 0 <= a) (hab : a <= b) (k : Nat) :
    a^(2^k : Nat) <= b^(2^k : Nat) := by
  induction k with
  | zero => simpa only [Nat.pow_zero, Semiring.pow_one] using hab
  | succ k ih =>
    let u := a^(2^k : Nat)
    let v := b^(2^k : Nat)
    have hu : 0 <= u := nonneg_pow _ ha _
    have huv : u <= v := ih
    have hh := OrderedRing.mul_nonneg (a := v-u) (b := v+u) (by grind) (by grind)
    rw [Nat.pow_succ, Nat.mul_two, Semiring.pow_add, Semiring.pow_add]
    change u*u <= v*v
    grind

theorem pow_two_pow_lt_iff {a b : R} (ha : 0 <= a) (hb : 0 <= b) (k : Nat) :
    a^(2^k : Nat) < b^(2^k : Nat) <-> a < b := by
  constructor
  . intro h
    by_cases hba : b <= a
    . have := pow_two_pow_le hb hba k; grind
    . grind
  . intro h
    have := pow_two_pow_le ha (show a <= b by grind) k
    have hinj := pow_two_pow_inj a b ha hb k
    grind

/-- Compare an exact dyadic power with a candidate float or a rounding midpoint without evaluating a root. -/
theorem dyadic_rounding_threshold {x r t : R} {m k : Nat} (hr : IsDyadicPower x m k r) (ht : 0 <= t) :
    (t < r <-> t^(2^k : Nat) < x^m) /\ (r < t <-> x^m < t^(2^k : Nat)) := by
  rw [<- hr.2.2]
  exact And.intro ((pow_two_pow_lt_iff ht hr.2.1 k).symm) ((pow_two_pow_lt_iff hr.2.1 ht k).symm)

/-- Clear positive denominators before comparing powers. The integer certificate applies in any
ordered field, including one containing an irrational root. -/
theorem frac_pow_lt_iff (a b c d p q : Nat) (hb : 0 < b) (hd : 0 < d) :
    ((a : R) / (b : R))^p < ((c : R) / (d : R))^q <-> a^p * d^q < c^q * b^p := by
  have bp : 0 < ((b^p : Nat) : R) := OrderedRing.pos_natCast_of_pos _ (Nat.pow_pos hb)
  have dq : 0 < ((d^q : Nat) : R) := OrderedRing.pos_natCast_of_pos _ (Nat.pow_pos hd)
  simp only [Field.div_eq_mul_inv, CommSemiring.mul_pow, <- Field.inv_pow, <- Semiring.natCast_pow]
  rw [Field.IsOrdered.lt_mul_inv_iff_mul_lt _ _ dq,
    show ((a^p : Nat) : R) * Inv.inv ((b^p : Nat) : R) * ((d^q : Nat) : R) =
      (((a^p : Nat) : R) * ((d^q : Nat) : R)) * Inv.inv ((b^p : Nat) : R) by grind,
    Field.IsOrdered.mul_inv_lt_iff_lt_mul _ _ bp, <- Semiring.natCast_mul, <- Semiring.natCast_mul]
  exact Iff.intro (OrderedRing.lt_of_natCast_lt_natCast _ _) (OrderedRing.natCast_lt_natCast_of_lt _ _)

/-- Positive denominator certificates are invariant under the choice of ordered field. -/
theorem frac_pow_lt_rat (a b c d p q : Nat) (hb : 0 < b) (hd : 0 < d) :
    ((a : R) / (b : R))^p < ((c : R) / (d : R))^q <-> ((a : Rat)/b)^p < ((c : Rat)/d)^q :=
  (frac_pow_lt_iff (R := R) a b c d p q hb hd).trans (frac_pow_lt_iff (R := Rat) a b c d p q hb hd).symm

/-- An integer power identity determines the nonnegative root in any linearly ordered field. -/
theorem nat_witness_iff (x m k w : Nat) (hw : w ^ (2 ^ k) = x ^ m) (r : R) :
    IsDyadicPower (x : R) m k r <-> r = (w : R) := by
  have h : IsDyadicPower (x : R) m k (w : R) := by
    refine And.intro OrderedRing.natCast_nonneg (And.intro OrderedRing.natCast_nonneg ?_)
    simpa only [Semiring.natCast_pow] using congrArg (fun n : Nat => (n : R)) hw

  exact Iff.intro (fun hr => dyadic_power_unique hr h) (fun hr => by rwa [hr])

theorem perfect_power_dyadic (a r : R) (ha : 0 <= a) (m k : Nat) :
    IsDyadicPower (a^(2^k : Nat)) m k r <-> r = a^m := by
  have h : IsDyadicPower (a^(2^k : Nat)) m k (a^m) := by
    refine And.intro (nonneg_pow a ha _) (And.intro (nonneg_pow a ha _) ?_)
    rw [power_of_power, power_of_power, Nat.mul_comm]

  exact Iff.intro (fun hr => dyadic_power_unique hr h) (fun hr => by rwa [hr])

theorem pow_81_three_quarters (r : R) : IsDyadicPower 81 3 2 r <-> r = 27 := by
  simpa only [Semiring.natCast_eq_ofNat] using nat_witness_iff 81 3 2 27 (by decide +kernel) r

/-- For the binary64 input just below 2^-1024, the 7/8 power lies strictly between the rounding midpoint and the upper neighbor. -/
theorem seven_eighths_rounding_bracket :
    let x : Rat := (2^50-1) / 2^1074
    let lo : Rat := (2^50-1) / 2^946
    let hi : Rat := lo + 1 / 2^949
    ((lo+hi)/2)^8 < x^7 /\ x^7 < hi^8 := by decide +kernel

end CCMath.Math.Power.Pow
