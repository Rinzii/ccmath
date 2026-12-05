/- SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception -/
import CCMath.FP.DyadicFloat
import CCMath.FP.FPBits
import CCMath.Math.Power.Pow.Binary64Grid

namespace CCMath.Math.Power.Pow
open CCMath.FP

/-- Every finite binary64 operand has the same value in the 128-bit dyadic accumulator. The sign field also survives import when the value is zero. -/
theorem accumulator_input (x : BitVec 64) (hx : (fields Layout.binary64 x).biasedExponent.toNat < 2047) :
    let d := DyadicFloat.ofFPBits 128 Layout.binary64 x
    (FPBits.datum .binary64 x).value = some d.value ∧ d.negative = FPBits.sign .binary64 x ∧ d.Normalized := by
  have h := DyadicFloat.importFinite_spec _ _ (DyadicFloat.importFinite_binary64 x hx)
  exact ⟨h.1, h.2.1.trans (Rep.isNeg_eq_sign Layout.binary64_wellFormed x).symm, h.2.2⟩

/-- The input and its two candidate results are the actual binary64 words from the 7/8 rounding witness. -/
theorem seven_eighths_encoded_bracket :
    let val := fun (x : BitVec 64) ↦ (DyadicFloat.ofFPBits 128 Layout.binary64 x).value
    let x := val 0x0003ffffffffffff
    let lo := val 0x07effffffffffff8
    let hi := val 0x07effffffffffff9
    ((lo + hi) / 2)^8 < x^7 ∧ x^7 < hi^8 := by
  let val := fun (x : BitVec 64) ↦ (DyadicFloat.ofFPBits 128 Layout.binary64 x).value
  have hx : val 0x0003ffffffffffff = (2^50-1) / 2^1074 := by decide +kernel
  have hlo : val 0x07effffffffffff8 = (2^50-1) / 2^946 := by decide +kernel
  have hhi : val 0x07effffffffffff9 = (2^50-1) / 2^946 + 1 / 2^949 := by decide +kernel
  dsimp only
  change ((val _ + val _) / 2)^8 < (val _)^7 ∧ (val _)^7 < (val _)^8
  rw [hx, hlo, hhi]
  exact seven_eighths_rounding_bracket

namespace FiniteFallback

def roundedIndex (x : Rat) (m k : Nat) (mode : RoundingMode) : Nat :=
  let d : Nat := 2^k
  let i := bisect (fun j ↦ decide ((grid64 j)^d ≤ x^m)) 63 0 0x7fefffffffffffff
  let l := grid64 i
  let h := grid64 (i+1)
  select mode false i (l^d) (((l+h)/2)^d) (h^d) (x^m)

private theorem roundedIndex_cell (x : Rat) (m k i : Nat) (mode : RoundingMode)
    (bound : i+1 < 0x7fefffffffffffff)
    (lo : (grid64 i)^(2^k : Nat) < x^m) (hi : x^m < (grid64 (i+1))^(2^k : Nat)) :
    roundedIndex x m k mode = select mode false i ((grid64 i)^(2^k : Nat))
      (((grid64 i + grid64 (i+1))/2)^(2^k : Nat)) ((grid64 (i+1))^(2^k : Nat)) (x^m) := by
  have low := Rat.pow_nonneg (n := 2^k) (grid64_nonneg i)
  have high := (pow_two_pow_lt_iff (grid64_nonneg _) (grid64_nonneg _) k).mpr (grid64_strict bound)
  have h := binary64_power_brackets x m k (Std.le_of_lt (Std.lt_of_le_of_lt low lo)) (Std.le_of_lt (Std.lt_trans hi high))
  dsimp only [roundedIndex]
  rw [strict_cell_unique lo hi h.2.1 h.2.2]

def finiteProblem (x y : BitVec 64) : Option (Rat × Nat × Nat) := do
  let b ← (FPBits.datum .binary64 x).value
  let ⟨neg, .finite mant exp⟩ := FPBits.datum .binary64 y | none
  let (m,k) := exponentParts mant exp
  if b ≤ 0 then none else some (if neg then 1/b else b, m, k)

/-- Exact reference on the finite result grid, not a cost bound for the production kernel. -/
def roundFinite (x y : BitVec 64) (mode : RoundingMode) : Option Nat := do
  let (base,m,k) ← finiteProblem x y
  if (grid64 0x7fefffffffffffff)^(2^k : Nat) < base^m then none else some (roundedIndex base m k mode)

private theorem roundFinite_cell {x y : BitVec 64} {base : Rat} {m k : Nat} (mode : RoundingMode) (i : Nat)
    (decode : finiteProblem x y = some (base,m,k)) (bound : i+1 < 0x7fefffffffffffff)
    (lo : (grid64 i)^(2^k : Nat) < base^m) (hi : base^m < (grid64 (i+1))^(2^k : Nat)) :
    roundFinite x y mode = some (select mode false i ((grid64 i)^(2^k : Nat))
      (((grid64 i+grid64 (i+1))/2)^(2^k : Nat)) ((grid64 (i+1))^(2^k : Nat)) (base^m)) := by
  have high := (pow_two_pow_lt_iff (grid64_nonneg _) (grid64_nonneg _) k).mpr (grid64_strict bound)
  have hn : ¬(grid64 0x7fefffffffffffff)^(2^k : Nat) < base^m := by grind
  simp [roundFinite, decode, hn, roundedIndex_cell base m k i mode bound lo hi]

/-- The exact result is the odd integer halfway between the two decoded, even integers. -/
theorem fourth_root_midpoint :
    (FPBits.datum .binary64 0x40b9a10000000000).value = some 6561 ∧
    (FPBits.datum .binary64 0x4011000000000000).value = some (17/4) ∧
    (FPBits.datum .binary64 0x434d9fe779881944).value = some ((9 : Rat)^17-1) ∧
    (FPBits.datum .binary64 0x434d9fe779881945).value = some ((9 : Rat)^17+1) ∧
    IsDyadicPower (6561 : Rat) 17 2 (9^17) := by
  refine ⟨by decide +kernel, by decide +kernel, by decide +kernel, by decide +kernel, ?_⟩
  exact ⟨by decide, by decide +kernel, by decide +kernel⟩

theorem fourth_root_encoded_rounding (mode : RoundingMode) :
    roundFinite 0x40b9a10000000000 0x4011000000000000 mode =
      some (if mode = .upward then 0x434d9fe779881945 else 0x434d9fe779881944) := by
  rw [roundFinite_cell (x := 0x40b9a10000000000) (y := 0x4011000000000000) (base := 6561) (m := 17) (k := 2) mode 0x434d9fe779881944
    (by decide +kernel) (by decide +kernel) (by decide +kernel) (by decide +kernel)]
  cases mode <;> decide +kernel

private theorem neg_power_value (m k : Nat) :
    (m : Rat) * (2 : Rat)^(-(k : Int)) = (m : Rat) / ((2^k : Nat) : Rat) := by
  rw [Rat.zpow_neg, Rat.zpow_natCast, Rat.div_def, Rat.natCast_pow]; rfl

set_option exponentiation.threshold 1074 in
private theorem grid_fraction (i m k : Nat) (h : units i * 2^k = m * 2^1074) :
    grid64 i = (m : Rat) / ((2^k : Nat) : Rat) := by
  change (units i : Rat) * (2 : Rat)^(-(1074 : Nat) : Int) = _
  rw [neg_power_value]
  let a : Rat := ((2^1074 : Nat) : Rat)
  let b : Rat := ((2^k : Nat) : Rat)
  have ha : 0 < a := Rat.natCast_lt_natCast.mpr (Nat.two_pow_pos _)
  have hb : 0 < b := Rat.natCast_lt_natCast.mpr (Nat.two_pow_pos _)
  have he := congrArg (fun n : Nat ↦ (n : Rat)) h
  simp only [Rat.natCast_mul] at he
  change (units i : Rat) * b = (m : Rat) * a at he
  change (units i : Rat) / a = (m : Rat) / b
  have h₁ := Rat.div_mul_cancel (a := (units i : Rat)) (Rat.ne_of_gt ha)
  have h₂ := Rat.div_mul_cancel (a := (m : Rat)) (Rat.ne_of_gt hb)
  grind

set_option exponentiation.threshold 917 in
private theorem small_problem : finiteProblem 0x09efffffffffff80 0x3ff0800000000000 =
    some ((9007199254740864 : Rat) / ((2^917 : Nat) : Rat),33,5) := by
  have hx : FPBits.datum .binary64 (0x09efffffffffff80 : BitVec 64) = ⟨false,.finite 9007199254740864 (-917)⟩ := by decide +kernel
  have hy : FPBits.datum .binary64 (0x3ff0800000000000 : BitVec 64) = ⟨false,.finite 4644337115725824 (-52)⟩ := by decide +kernel
  have parts : exponentParts 4644337115725824 (-52) = (33,5) := by decide +kernel
  let x : Rat := (9007199254740864 : Rat) / ((2^917 : Nat) : Rat)
  have pos : 0 < x := (Rat.lt_div_iff (Rat.natCast_lt_natCast.mpr (Nat.two_pow_pos _))).mpr (by rw [Rat.zero_mul]; decide +kernel)
  have scale := neg_power_value 9007199254740864 917
  change (9007199254740864 : Rat)*2^(-917 : Int) = x at scale
  unfold finiteProblem
  rw [hx,hy]
  change (if 1*((9007199254740864 : Rat)*2^(-917 : Int)) ≤ 0 then none else
    some (1*((9007199254740864 : Rat)*2^(-917 : Int)), exponentParts 4644337115725824 (-52))) = _
  rw [Rat.one_mul, scale, ite_eq_right (Std.not_le.mpr pos), parts]

private theorem midpoint_fraction (a b k : Nat) :
    ((a : Rat)/((2^k : Nat) : Rat) + (b : Rat)/((2^k : Nat) : Rat))/2 =
      ((a+b : Nat) : Rat) / ((2^(k+1) : Nat) : Rat) := by
  rw [Nat.pow_succ, Rat.natCast_mul, Rat.natCast_add]
  simp only [Rat.div_def, Rat.inv_mul_rev]
  change _ = ((a : Rat)+(b : Rat)) * ((2 : Rat)⁻¹ * _)
  grind

set_option exponentiation.threshold 945 in
/-- Clear the denominators before taking powers. The decoded quantities have small
numerators even though their powered denominators have tens of thousands of bits. -/
private theorem tiny_cut :
    let x : Rat := (9007199254740864 : Rat) / ((2^917 : Nat) : Rat)
    let l := grid64 0x083fffffffffff7c
    let h := grid64 (0x083fffffffffff7c+1)
    l^32 < x^33 ∧ x^33 < ((l+h)/2)^32 ∧ x^33 < h^32 := by
  dsimp only
  have l : grid64 0x083fffffffffff7c = (9007199254740860 : Rat) / ((2^944 : Nat) : Rat) := grid_fraction _ _ _ (by decide +kernel)
  have h : grid64 (0x083fffffffffff7c+1) = (9007199254740861 : Rat) / ((2^944 : Nat) : Rat) := grid_fraction _ _ _ (by decide +kernel)
  have mid : (grid64 0x083fffffffffff7c + grid64 (0x083fffffffffff7c+1))/2 =
      (18014398509481721 : Rat) / ((2^945 : Nat) : Rat) := by
    rw [l,h]; exact midpoint_fraction _ _ 944
  rw [mid,l,h]
  refine ⟨?_, ?_, ?_⟩
  · exact (frac_pow_lt_iff (R := Rat) 9007199254740860 (2^944) 9007199254740864 (2^917) 32 33
      (Nat.two_pow_pos _) (Nat.two_pow_pos _)).mpr (by decide +kernel)
  · exact (frac_pow_lt_iff (R := Rat) 9007199254740864 (2^917) 18014398509481721 (2^945) 33 32
      (Nat.two_pow_pos _) (Nat.two_pow_pos _)).mpr (by decide +kernel)
  · exact (frac_pow_lt_iff (R := Rat) 9007199254740864 (2^917) 9007199254740861 (2^944) 33 32
      (Nat.two_pow_pos _) (Nat.two_pow_pos _)).mpr (by decide +kernel)

private theorem select_below_mid (i : Nat) (mode : RoundingMode) {lo mid hi t : Rat}
    (hl : lo < t) (hm : t < mid) (hh : t < hi) :
    select mode false i lo mid hi t = (if mode = .upward then i+1 else i) := by
  cases mode <;> simp [select, Std.ne_of_lt hl, (Std.ne_of_lt hh).symm, (Std.ne_of_lt hm).symm,
    Std.not_lt.mpr (Std.le_of_lt hm)]

/-- The 33/32 power is strictly above the lower neighbor but below the midpoint. -/
theorem thirty_three_32_encoded_rounding (mode : RoundingMode) :
    roundFinite 0x09efffffffffff80 0x3ff0800000000000 mode =
      some (if mode = .upward then 0x083fffffffffff7d else 0x083fffffffffff7c) := by
  let x : Rat := (9007199254740864 : Rat) / ((2^917 : Nat) : Rat)
  rw [roundFinite_cell (x := 0x09efffffffffff80) (y := 0x3ff0800000000000) (base := x) (m := 33) (k := 5) mode 0x083fffffffffff7c
    small_problem (by decide +kernel) tiny_cut.1 tiny_cut.2.2]
  exact congrArg some (select_below_mid _ mode tiny_cut.1 tiny_cut.2.1 tiny_cut.2.2)

end FiniteFallback
end CCMath.Math.Power.Pow
