/- SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception -/
import CCMath.FP.FPBits
import CCMath.Math.Power.Pow.FiniteFallback

namespace CCMath.Math.Power.Pow.FiniteFallback
open CCMath.FP

/-- Number of smallest subnormals in the magnitude represented by `i`. -/
def units (i : Nat) : Nat :=
  let e := i / 2^52
  let t := i % 2^52
  if e = 0 then t else (2^52 + t) * 2^(e-1)

/-- The step at a binade boundary changes the scale but leaves no gap in the encoding order. -/
theorem units_succ (i : Nat) : units i < units (i+1) := by
  let e := i / 2^52
  let t := i % 2^52
  change (if e = 0 then t else (2^52 + t) * 2^(e-1)) < _
  by_cases carry : t + 1 = 2^52
  . have h1 : (i+1) / 2^52 = e+1 := by dsimp [e,t] at *; omega
    have h2 : (i+1) % 2^52 = 0 := by dsimp [t] at *; omega
    simp only [units, h1, h2, Nat.succ_ne_zero, ite_false, Nat.add_zero, Nat.succ_sub_one]
    split
    . next h => rw [h]; simp; omega
    . next h =>
      have he : e = e-1+1 := by omega
      have hp : 2^e = 2^(e-1)*2 := by conv => lhs; rw [he, Nat.pow_succ]
      rw [hp, show 2^52 + t = 2^53-1 by omega]
      have := Nat.two_pow_pos (e-1); omega
  . have h1 : (i+1) / 2^52 = e := by dsimp [e,t] at *; omega
    have h2 : (i+1) % 2^52 = t+1 := by dsimp [t] at *; omega
    simp only [units, h1, h2]
    split
    . exact Nat.lt_succ_self _
    . exact Nat.mul_lt_mul_of_pos_right (by omega) (Nat.two_pow_pos _)

theorem units_strict {a b : Nat} (h : a < b) : units a < units b := by
  induction b with
  | zero => omega
  | succ b ih =>
    by_cases he : a = b
    . subst a; exact units_succ _
    . exact Nat.lt_trans (ih (by omega)) (units_succ _)

/-- `i` ranges from positive zero through the largest finite binary64 magnitude, inclusive. -/
def grid64 (i : Nat) : Rat := (units i : Rat) * (2 : Rat)^(-1074 : Int)

theorem grid64_nonneg (i : Nat) : 0 <= grid64 i :=
  Rat.mul_nonneg Rat.natCast_nonneg (Rat.le_of_lt (Rat.zpow_pos (by decide)))

theorem grid64_strict {a b : Nat} (h : a < b) : grid64 a < grid64 b :=
  Rat.mul_lt_mul_of_pos_right (Rat.natCast_lt_natCast.mpr (units_strict h)) (Rat.zpow_pos (by decide))

theorem grid64_decode (i : Nat) (hf : i <= 0x7fefffffffffffff) :
    (FPBits.datum .binary64 (BitVec.ofNat 64 i)).value = some (grid64 i) := by
  let bits := BitVec.ofNat 64 i
  let e := i / 2^52
  let t := i % 2^52
  have hb : bits.toNat = i := Nat.mod_eq_of_lt (by omega)
  have hs : (fields Layout.binary64 bits).sign = false := by
    change bits.toNat.testBit 63 = false
    rw [hb, Nat.testBit_eq_decide_div_mod_eq]; simp; omega
  have he : (fields Layout.binary64 bits).biasedExponent.toNat = e := by
    change (bits.toNat >>> 52) % 2^11 = e
    rw [hb, Nat.shiftRight_eq_div_pow, Nat.mod_eq_of_lt (by omega)]
  have ht : (fields Layout.binary64 bits).significand.toNat = t := by
    change (bits.toNat >>> 0) % 2^52 = t
    rw [hb, Nat.shiftRight_zero]
  let F := fields Layout.binary64 bits
  change (Datum.mk F.sign (interchangeMagnitude Layout.binary64 F.biasedExponent.toNat F.significand.toNat)).value = _
  dsimp only [F]
  rw [hs, he, ht]
  have hn : Ne e 2047 := by dsimp [e]; omega
  change (Datum.mk false (if e = 2047 then _ else if e = 0 then .finite t (-1074) else
    .finite (2^52 + t) ((e : Int)-1023-52))).value = _
  simp only [hn, ite_false, grid64, units]
  change _ = some (((if e = 0 then t else (2^52+t)*2^(e-1) : Nat) : Rat) * _)
  by_cases hz : e = 0
  . simp only [hz, ite_true, Datum.value, Bool.false_eq_true, ite_false, Rat.one_mul]
  . simp only [hz, ite_false, Datum.value, Bool.false_eq_true, Rat.one_mul, Rat.natCast_mul, Rat.natCast_pow]
    rw [Rat.mul_assoc]
    congr 2
    change (2 : Rat)^((e : Int)-1023-52) = 2^((e-1 : Nat) : Int) * 2^(-1074 : Int)
    rw [<- Rat.zpow_add (by decide : Ne (2 : Rat) 0)]; congr 1; omega

/-- The finite grid takes at most 63 bisections. The range hypotheses exclude overflow. -/
theorem binary64_power_brackets (x : Rat) (m k : Nat)
    (ha : 0 <= x^m) (hb : x^m <= (grid64 0x7fefffffffffffff)^(2^k : Nat)) :
    let i := bisect (fun j => decide ((grid64 j)^(2^k : Nat) <= x^m)) 63 0 0x7fefffffffffffff
    i+1 <= 0x7fefffffffffffff /\ (grid64 i)^(2^k : Nat) <= x^m /\ x^m <= (grid64 (i+1))^(2^k : Nat) := by
  have hzero : (grid64 0)^(2^k : Nat) = 0 := by
    rw [show grid64 0 = 0 by decide +kernel]
    have hp := Nat.two_pow_pos k
    cases h : 2^k with
    | zero => omega
    | succ n => rw [Rat.pow_succ, Rat.mul_zero]
  exact (power_brackets grid64 x m k 63 0 _ (by decide +kernel) (by decide +kernel) (by rwa [hzero]) hb).2

/-- Distinct adjacent cells cannot both strictly contain the same powered target. -/
theorem strict_cell_unique {x : Rat} {m k i j : Nat}
    (lo : (grid64 i)^(2^k : Nat) < x^m) (hi : x^m < (grid64 (i+1))^(2^k : Nat))
    (jl : (grid64 j)^(2^k : Nat) <= x^m) (ju : x^m <= (grid64 (j+1))^(2^k : Nat)) : j = i := by
  have ordered {a b : Nat} (h : grid64 a < grid64 b) : a < b := by
    by_cases hab : a = b
    . subst a; grind
    . by_cases hba : b < a
      . have := grid64_strict hba; grind
      . omega
  have h1 := ordered ((pow_two_pow_lt_iff (grid64_nonneg j) (grid64_nonneg (i+1)) k).mp (Std.lt_of_le_of_lt jl hi))
  have h2 := ordered ((pow_two_pow_lt_iff (grid64_nonneg i) (grid64_nonneg (j+1)) k).mp (Std.lt_of_lt_of_le lo ju))
  omega

/-- Strip the common powers of two before raising either side of a comparison. -/
def reduceExponent : Nat -> Nat -> Prod Nat Nat
  | m, 0 => (m, 0)
  | m, k+1 => if m%2 = 0 then reduceExponent (m/2) k else (m, k+1)

theorem reduceExponent_value (m k : Nat) :
    let (p,q) := reduceExponent m k
    (p : Rat)/2^q = (m : Rat)/2^k := by
  induction k generalizing m with
  | zero => rfl
  | succ k ih =>
    simp only [reduceExponent]; split
    . next h =>
      rw [ih, Rat.pow_succ]
      have hm : m = m/2 * 2 := by omega
      have hc := congrArg (fun n : Nat => (n : Rat)) hm
      rw [Rat.natCast_mul] at hc
      change (m : Rat) = ((m/2 : Nat) : Rat)*2 at hc
      rw [hc, Rat.div_def, Rat.div_def, Rat.inv_mul_rev, <- Rat.mul_assoc _ (Inv.inv (2 : Rat)),
        Rat.mul_assoc _ 2, Rat.mul_inv_cancel 2 (by decide), Rat.mul_one]
    . rfl

/-- Magnitude of a decoded exponent, without assuming a bound on its reduced denominator. -/
def exponentParts (m : Nat) : Int -> Prod Nat Nat
  | .ofNat e => (m*2^e, 0)
  | .negSucc e => reduceExponent m (e+1)

theorem exponentParts_value (m : Nat) (e : Int) :
    let (p,q) := exponentParts m e
    (p : Rat)/2^q = (m : Rat)*(2 : Rat)^e := by
  cases e with
  | ofNat e => simp [exponentParts, Rat.natCast_mul, Rat.natCast_pow, Rat.zpow_natCast, Rat.div_def, show Inv.inv (1 : Rat) = 1 by decide +kernel, Rat.mul_one]
  | negSucc e =>
    change (reduceExponent m (e+1)).fst / (2 : Rat)^(reduceExponent m (e+1)).snd = _
    rw [show ((reduceExponent m (e+1)).fst : Rat)/2^(reduceExponent m (e+1)).snd = _ from reduceExponent_value m (e+1)]
    change (m : Rat)/2^(e+1) = (m : Rat)*2^(-((e+1 : Nat) : Int))
    rw [Rat.zpow_neg, Rat.zpow_natCast, Rat.div_def]

end CCMath.Math.Power.Pow.FiniteFallback
