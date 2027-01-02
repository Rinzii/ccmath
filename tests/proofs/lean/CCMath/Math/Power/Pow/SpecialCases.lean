/-
Copyright (c) Ian Pike
Copyright (c) CCMath contributors

CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
See LICENSE for more information.

SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
-/

/-! Binary64 `pow_impl` through the finite domain check and sign selection. For bit-preserving
inputs and nontrapping execution, these decisions are independent of the rounding direction.
The model stops before arithmetic; it does not specify exception flags, errno, NaN payloads,
platform builtins or the final result of a continuation. Source binding pins the C++ fragments;
`BitVec.ctz`, bit casts and finite comparisons model their binary64 semantics, not compiler execution. -/

namespace CCMath.Math.Power.Pow.SpecialCases

abbrev Word := BitVec 64

def one : Word := 0x3ff0000000000000
def inf : Word := 0x7ff0000000000000
def signed (w : Word) (neg : Bool) : Word := if neg then w ||| 0x8000000000000000 else w

def mag (w : Word) : Nat := w.toNat &&& (2^63 - 1)

private def lowBit (w : Word) : Nat := (w ||| inf).ctz.toNat
private def bitSum (w : Word) : Nat := ((w &&& inf) >>> 52).toNat + lowBit w

def oddInteger (w : Word) : Bool := bitSum w == 1023 + 52
def isInteger (w : Word) : Bool := decide (1023 + 52 <= bitSum w)

private def early {A : Type} (answer : Word -> A) (nan rest : A) (x y : Word) : A :=
  if mag y = 0 then answer one
  else if x = one then answer one
  else if inf.toNat < mag x \/ inf.toNat < mag y then nan
  else if mag x = 0 then answer (signed (if y.msb then inf else 0) (x.msb && oddInteger y))
  else if mag x = inf.toNat then answer (signed (if y.msb then 0 else inf) (x.msb && oddInteger y))
  else if mag y = inf.toNat then
    if mag x = one.toNat then answer one
    else if y.msb then answer (if mag x < one.toNat then inf else 0)
    else answer (if mag x < one.toNat then 0 else inf)
  else rest

def exceptional (x y : Word) : Option Word := early some none none x y

inductive Action where
  | answer (bits : Word)
  | quietNaN
  | proceed (base : Word) (signMask : Word)

/-- At this point both operands are finite and nonzero, so `base < 0.0` is its sign bit. -/
private def finiteTail (x y : Word) : Action :=
  if x.msb && !isInteger y then .quietNaN
  else if x.msb then .proceed (x &&& 0x7fffffffffffffff) (if oddInteger y then 0x8000000000000000 else 0)
  else .proceed x 0

def dispatch (x y : Word) : Action := early .answer .quietNaN (finiteTail x y) x y

def exponent (w : Word) : Nat := w.toNat / 2^52 % 2048
def fraction (w : Word) : Nat := w.toNat % 2^52

def numeric (w : Word) : Prop := exponent w = 2047 -> fraction w = 0

/-- Compare the magnitude with one in units of 2^-1074. An all-ones exponent denotes infinity for numeric inputs. -/
def magnitudeOrder (w : Word) : Ordering :=
  if exponent w = 2047 then .gt
  else if exponent w = 0 then compare (fraction w) (2^1074)
  else compare ((2^52 + fraction w) * 2^(exponent w - 1)) (2^1074)

def infiniteLimit (w : Word) (negativeExponent : Bool) : Word :=
  match magnitudeOrder w with
  | .eq => one
  | .lt => if negativeExponent then inf else 0
  | .gt => if negativeExponent then 0 else inf

private theorem mag_parts (w : Word) : mag w = exponent w * 2^52 + fraction w := by
  simp only [mag, exponent, fraction, Nat.and_two_pow_sub_one_eq_mod]
  omega

set_option exponentiation.threshold 1074 in
private theorem magnitude_order (w : Word) : magnitudeOrder w = compare (mag w) one.toNat := by
  have hm := mag_parts w
  have hf : fraction w < 2^52 := Nat.mod_lt _ (by decide)
  change mag w = exponent w * 2^52 + fraction w at hm
  change magnitudeOrder w = compare (mag w) (1023 * 2^52)
  unfold magnitudeOrder
  split
  . exact (Nat.compare_eq_gt.mpr (by omega)).symm
  split
  . rw [Nat.compare_eq_lt.mpr (by omega), Nat.compare_eq_lt.mpr (by omega)]
  rename_i he
  by_cases small : exponent w < 1023
  . have hp : 2^(exponent w - 1) <= 2^1021 := Nat.pow_le_pow_right (by decide) (by omega)
    have h := Nat.mul_lt_mul_of_lt_of_le (Nat.add_lt_add_left hf (2^52)) hp (Nat.two_pow_pos _)
    rw [Nat.compare_eq_lt.mpr (by omega), Nat.compare_eq_lt.mpr (by omega)]
  by_cases bias : exponent w = 1023
  . rw [bias]
    by_cases zero : fraction w = 0
    . rw [zero, Nat.compare_eq_eq.mpr (by decide +kernel), Nat.compare_eq_eq.mpr (by omega)]
    . have h := Nat.mul_lt_mul_of_pos_right (Nat.lt_add_of_pos_right (Nat.pos_of_ne_zero zero) : 2^52 < 2^52 + fraction w) (Nat.two_pow_pos 1022)
      rw [Nat.compare_eq_gt.mpr (by omega), Nat.compare_eq_gt.mpr (by omega)]
  . have hp : 2^1022 < 2^(exponent w - 1) := Nat.pow_lt_pow_right (by decide) (by omega)
    have h1 := Nat.mul_lt_mul_of_pos_left hp (Nat.two_pow_pos 52)
    have h2 := Nat.mul_le_mul_right (2^(exponent w - 1)) (Nat.le_add_right (2^52) (fraction w))
    rw [Nat.compare_eq_gt.mpr (by omega), Nat.compare_eq_gt.mpr (by omega)]

theorem zero_exponent (x : Word) (negative : Bool) : exceptional x (signed 0 negative) = some one := by
  cases negative <;> rfl

theorem one_base (y : Word) : exceptional one y = some one := by
  by_cases h : mag y = 0 <;> simp [exceptional, early, h]

theorem infinite_exponent (x : Word) (negative : Bool) (hx : numeric x) :
    exceptional x (signed inf negative) = some (infiniteLimit x negative) := by
  have hm := mag_parts x
  have hf : fraction x < 2^52 := Nat.mod_lt _ (by decide)
  have he : exponent x < 2048 := Nat.mod_lt _ (by decide)
  have bound : Not (inf.toNat < mag x) := by
    change Not (2047 * 2^52 < mag x)
    by_cases h : exponent x = 2047
    . have := hx h; omega
    . omega
  have hone : x = one -> mag x = one.toNat := by rintro rfl; decide +kernel
  have zero_lt : 0 < one.toNat := by decide +kernel
  have one_lt : one.toNat < inf.toNat := by decide +kernel
  unfold infiniteLimit
  rw [magnitude_order]
  have hy : mag (signed inf negative) = inf.toNat /\ (signed inf negative).msb = negative /\
      oddInteger (signed inf negative) = false := by cases negative <;> decide +kernel
  have hinf : Ne inf.toNat 0 := by decide +kernel
  have sign_id (w : Word) : signed w false = w := rfl
  simp only [exceptional, early, hy.1, hy.2.1, hy.2.2, hinf, bound, Nat.lt_irrefl, or_self,
    Bool.and_false, sign_id, reduceIte]
  split
  next h => rw [hone h, Nat.compare_eq_eq.mpr rfl]
  split
  next h => rw [h, Nat.compare_eq_lt.mpr zero_lt]
  split
  next h => rw [h, Nat.compare_eq_gt.mpr one_lt]
  split
  next h => rw [h, Nat.compare_eq_eq.mpr rfl]
  next h =>
    by_cases lt : mag x < one.toNat
    . rw [Nat.compare_eq_lt.mpr lt]; cases negative <;> simp [lt]
    . have gt : one.toNat < mag x := by omega
      rw [Nat.compare_eq_gt.mpr gt]; cases negative <;> simp [lt]

/-- Magnitude of a finite binary64 value in units of its least positive subnormal. -/
def units (w : Word) : Nat :=
  if exponent w = 0 then fraction w else (2^52 + fraction w) * 2^(exponent w - 1)

def integralValue (w : Word) : Prop := Dvd.dvd (2^1074) (units w)
def oddValue (w : Word) : Prop := exists n : Nat, units w = 2^1074 * (2*n + 1)

private theorem bit_sum (w : Word) : bitSum w = exponent w + lowBit w := by
  unfold bitSum exponent
  rw [BitVec.ushiftRight_and_distrib, BitVec.toNat_and, BitVec.toNat_ushiftRight]
  change (w.toNat >>> 52 &&& (2^11 - 1)) + _ = _
  rw [Nat.and_two_pow_sub_one_eq_mod, Nat.shiftRight_eq_div_pow]

private theorem mask_top (w : Word) : (w ||| inf).getLsbD 52 = true := by
  rw [BitVec.getLsbD_or, show inf.getLsbD 52 = true by decide +kernel, Bool.or_true]

private theorem lowBit_bound (w : Word) : lowBit w <= 52 := by
  apply Nat.le_of_not_gt
  intro h
  exact Bool.noConfusion ((mask_top w).symm.trans (BitVec.getLsbD_false_of_lt_ctz h))

/-- In positions 0..52 the exponent mask supplies exactly the implicit leading one. -/
private theorem significand_bit (w : Word) (i : Nat) (hi : i <= 52) :
    (2^52 + fraction w).testBit i = (w ||| inf).getLsbD i := by
  rw [BitVec.getLsbD_or]
  by_cases top : i = 52
  . subst i
    have hf : fraction w < 2^52 := Nat.mod_lt _ (by decide)
    rw [Nat.testBit_two_pow_add_eq, Nat.testBit_lt_two_pow hf, show inf.getLsbD 52 = true by decide +kernel, Bool.or_true]
    rfl
  . have h : i < 52 := by omega
    rw [Nat.testBit_two_pow_add_gt h]
    have mask : inf.getLsbD i = false := by
      change (2^52 * 2047 : Nat).testBit i = false
      rw [Nat.testBit_two_pow_mul]
      simp [Nat.not_le_of_lt h]
    simp only [fraction, Nat.testBit_mod_two_pow, h, decide_true, Bool.true_and, mask, Bool.or_false, BitVec.testBit_toNat]

private theorem dvd_pow2_iff_bits (a k : Nat) :
    Dvd.dvd (2^k) a <-> forall i, i < k -> a.testBit i = false := by
  rw [Nat.dvd_iff_mod_eq_zero]
  constructor
  . intro hz i hi
    have h := congrArg (fun n : Nat => n.testBit i) hz
    simpa [Nat.testBit_mod_two_pow, hi] using h
  . intro bits
    apply Nat.eq_of_testBit_eq
    intro i
    by_cases hi : i < k <;> simp [Nat.testBit_mod_two_pow, hi, bits]

private theorem normal_dvd (w : Word) (normal : Ne (exponent w) 0) (k : Nat) :
    Dvd.dvd (2^k) (units w) <-> k <= lowBit w + (exponent w - 1) := by
  let s := exponent w - 1
  let t := lowBit w
  have bound := lowBit_bound w
  have nz : Ne (w ||| inf) 0 := by
    intro h
    have hb := mask_top w
    rw [h] at hb
    contradiction
  have first : (2^52 + fraction w).testBit t = true :=
    (significand_bit w t bound).trans (BitVec.getLsbD_true_ctz_of_ne_zero nz)
  change (Dvd.dvd (2^k) (units w) <-> k <= t + s)
  rw [dvd_pow2_iff_bits, units, ite_eq_right normal]
  constructor
  . intro bits
    apply Nat.le_of_not_gt
    intro h
    have hz := bits (t + s) h
    rw [Nat.testBit_mul_two_pow] at hz
    change (decide (s <= t + s) && (2^52 + fraction w).testBit (t + s - s)) = false at hz
    simp [first] at hz
  . intro hk i hi
    by_cases hs : s <= i
    . have small : i - s < t := by omega
      have hz := (significand_bit w (i - s) (by dsimp [t] at small; omega)).trans
        (BitVec.getLsbD_false_of_lt_ctz small)
      simpa only [Nat.testBit_mul_two_pow, show exponent w - 1 = s from rfl, hs, decide_true,
        Bool.true_and] using hz
    . simp [Nat.testBit_mul_two_pow, <- show s = exponent w - 1 from rfl, hs]

set_option exponentiation.threshold 1075 in
private theorem unit_dvd (w : Word) (nonzero : Ne (mag w) 0) (k : Nat) (hk : 1074 <= k) :
    Dvd.dvd (2^k) (units w) <-> k + 1 <= bitSum w := by
  rw [bit_sum]
  by_cases h : exponent w = 0
  . have hf : fraction w < 2^52 := Nat.mod_lt _ (by decide)
    have hm := mag_parts w
    have b := lowBit_bound w
    have hp : 2^1074 <= 2^k := Nat.pow_le_pow_right (by decide) hk
    simp only [units, h, reduceIte, Nat.zero_mul, Nat.zero_add] at *
    constructor
    . intro hd
      have := Nat.le_of_dvd (by omega : 0 < fraction w) hd
      omega
    . omega
  . rw [normal_dvd w h]; omega

/-- `is_integer` is called after both signed zeros have returned. On zero the helper itself
returns false. The finite hypothesis delimits the inputs with a finite mathematical value. -/
theorem integer_decoder (w : Word) (_finite : exponent w < 2047) (nonzero : Ne (mag w) 0) :
    isInteger w = true <-> integralValue w := by
  exact (decide_eq_true_iff).trans (unit_dvd w nonzero 1074 (by decide)).symm

private theorem odd_multiple (a k : Nat) :
    (exists n : Nat, a = 2^k * (2*n + 1)) <-> Dvd.dvd (2^k) a /\ Not (Dvd.dvd (2^(k+1)) a) := by
  rw [Nat.pow_succ]
  constructor
  . intro h
    cases h
    rename_i n hn
    subst a
    refine And.intro (Exists.intro _ rfl) ?_
    rw [Nat.mul_dvd_mul_iff_left (Nat.two_pow_pos _)]
    omega
  . intro ha
    cases ha
    rename_i hd h
    cases hd
    rename_i m hm
    subst a
    rw [Nat.mul_dvd_mul_iff_left (Nat.two_pow_pos _)] at h
    exact Exists.intro (m / 2) (congrArg (2^k * .) (by omega))

set_option exponentiation.threshold 1075 in
theorem odd_integer_decoder (w : Word) (_finite : exponent w < 2047) :
    oddInteger w = true <-> oddValue w := by
  unfold oddInteger oddValue
  rw [beq_iff_eq, odd_multiple]
  by_cases h : mag w = 0
  . have hm := mag_parts w
    have e : exponent w = 0 := by omega
    have f : fraction w = 0 := by omega
    have b := lowBit_bound w
    simp [units, e, f, bit_sum]; omega
  . rw [unit_dvd w h 1074 (by decide), unit_dvd w h 1075 (by decide)]; omega

theorem shifted_decoder_fails :
    Not (forall w : Word, exponent w < 2047 -> ((bitSum w == 1023 + 53) = true <-> oddValue w)) := by
  intro wrong
  have odd := (odd_integer_decoder one (by decide)).mp (by decide)
  have shifted := (wrong one (by decide)).mpr odd
  exact (by decide : Not ((bitSum one == 1023 + 53) = true)) shifted

private theorem finite_mag (w : Word) (h : exponent w < 2047) : mag w < inf.toNat := by
  have hm := mag_parts w
  have hf : fraction w < 2^52 := Nat.mod_lt _ (by decide)
  change mag w < 2047 * 2^52
  omega

private theorem nan_mag (w : Word) : inf.toNat < mag w <-> Not (numeric w) := by
  have hm := mag_parts w
  have hf : fraction w < 2^52 := Nat.mod_lt _ (by decide)
  have he : exponent w < 2048 := Nat.mod_lt _ (by decide)
  change 2047 * 2^52 < mag w <-> Not (exponent w = 2047 -> fraction w = 0)
  omega

theorem nan_operand (x y : Word) (h : Not (numeric x) \/ Not (numeric y)) (hx : Ne x one) (hy : Ne (mag y) 0) :
    dispatch x y = .quietNaN := by
  simp only [dispatch, early, hy, hx, nan_mag, h, reduceIte]

/-- All concrete returns of the original exceptional-bit model are also returns of the dispatcher. -/
theorem exceptional_return (x y bits : Word) (h : exceptional x y = some bits) :
    dispatch x y = .answer bits := by
  unfold exceptional early at h
  unfold dispatch early
  repeat' first | split at h <;> rename_i branch <;> simp only [branch, reduceIte] | contradiction
  all_goals cases h <;> rfl

private theorem finite_tail (x y : Word) (hx : exponent x < 2047) (xz : Ne (mag x) 0) (xo : Ne x one)
    (hy : exponent y < 2047) (yz : Ne (mag y) 0) : dispatch x y = finiteTail x y := by
  have bx := finite_mag x hx
  have by' := finite_mag y hy
  simp [dispatch, early, yz, xo, xz, Nat.not_lt_of_ge (Nat.le_of_lt bx),
    Nat.not_lt_of_ge (Nat.le_of_lt by'), Nat.ne_of_lt bx, Nat.ne_of_lt by']

theorem finite_domain_iff (x y : Word) (hx : exponent x < 2047) (xz : Ne (mag x) 0) (xo : Ne x one)
    (hy : exponent y < 2047) (yz : Ne (mag y) 0) :
    dispatch x y = .quietNaN <-> x.msb = true /\ Not (integralValue y) := by
  rw [finite_tail x y hx xz xo hy yz, <- integer_decoder y hy yz]
  cases sx : x.msb <;> cases iy : isInteger y <;> simp [finiteTail, sx, iy]

/-- Every quiet-NaN return, including the priority of the two identity cases. No assumption
on either input encoding, NaN kind, exponent parity or normality is needed. -/
theorem quiet_nan_iff (x y : Word) : dispatch x y = .quietNaN <->
    Ne (mag y) 0 /\ Ne x one /\ (Not (numeric x) \/ Not (numeric y) \/
      (exponent x < 2047 /\ Ne (mag x) 0 /\ x.msb = true /\ exponent y < 2047 /\ Not (integralValue y))) := by
  by_cases yz : mag y = 0
  . simp [dispatch, early, yz]
  by_cases xo : x = one
  . simp [dispatch, early, yz, xo]
  simp only [ne_eq, yz, xo, not_false_eq_true, true_and]
  by_cases nan : Not (numeric x) \/ Not (numeric y)
  . have result := nan_operand x y nan xo yz
    rcases nan with hx | hy <;> simp [*]
  have nx : numeric x := Classical.byContradiction fun h => nan (Or.inl h)
  have ny : numeric y := Classical.byContradiction fun h => nan (Or.inr h)
  simp only [nx, ny, not_true_eq_false, false_or]
  have xn : Not (inf.toNat < mag x) := fun h => (nan_mag x).mp h nx
  have yn : Not (inf.toNat < mag y) := fun h => (nan_mag y).mp h ny
  by_cases xz : mag x = 0
  . simp [dispatch, early, yz, xo, yn, xz]
  have inf_of_not_finite (w : Word) (numeric' : numeric w) (h : Not (exponent w < 2047)) : mag w = inf.toNat := by
    have hb : exponent w < 2048 := Nat.mod_lt _ (by decide)
    have e : exponent w = 2047 := by omega
    rw [mag_parts, numeric' e, e]; rfl
  by_cases xf : exponent x < 2047
  . by_cases yf : exponent y < 2047
    . simpa only [xf, xz, yf, not_false_eq_true, true_and] using finite_domain_iff x y xf xz xo yf yz
    . have yi := inf_of_not_finite y ny yf
      have xi := Nat.ne_of_lt (finite_mag x xf)
      simp only [dispatch, early, yz, xo, xn, yn, or_self, xz, xi, reduceIte]
      simp [yi, yf]
      split <;> (try split) <;> simp
  . simp only [dispatch, early, yz, xo, xn, yn, or_self, xz, reduceIte]
    simp [inf_of_not_finite x nx xf, xf]

private theorem abs_bits (x : Word) : x &&& 0x7fffffffffffffff = BitVec.ofNat 64 (mag x) := by
  apply BitVec.eq_of_toNat_eq
  have h : mag x < 2^63 := by rw [mag, Nat.and_two_pow_sub_one_eq_mod]; exact Nat.mod_lt _ (by decide)
  rw [BitVec.toNat_ofNat, Nat.mod_eq_of_lt (by omega : mag x < 2^64)]
  rfl

private theorem positive_abs (x : Word) (h : x.msb = false) : x = BitVec.ofNat 64 (mag x) := by
  have b := BitVec.toNat_lt_of_msb_false h
  unfold mag
  rw [Nat.and_two_pow_sub_one_eq_mod, Nat.mod_eq_of_lt b, BitVec.ofNat_toNat]
  rfl

open Classical in
/-- The continuation gets `|x|` and precisely the sign of a negative base to an odd integer
power. This does not assert that downstream rounding honors that sign. -/
theorem finite_continuation (x y : Word) (hx : exponent x < 2047) (xz : Ne (mag x) 0) (xo : Ne x one)
    (hy : exponent y < 2047) (yz : Ne (mag y) 0) (domain : x.msb = true -> integralValue y) :
    dispatch x y = .proceed (BitVec.ofNat 64 (mag x))
      (if x.msb = true /\ oddValue y then 0x8000000000000000 else 0) := by
  classical
  rw [finite_tail x y hx xz xo hy yz, <- odd_integer_decoder y hy]
  cases sx : x.msb
  . simp [finiteTail, sx, <- positive_abs x sx]
  . have iy := (integer_decoder y hy yz).mpr (domain sx)
    simp [finiteTail, sx, iy]
    exact abs_bits x

open Classical in
/-- The full sign rule for either sign of zero and infinity at every finite nonzero exponent.
The exponent sign chooses the magnitude; only an odd integer preserves the base sign. -/
theorem zero_or_infinite_base (baseInf neg : Bool) (y : Word) (hy : exponent y < 2047) (yz : Ne (mag y) 0) :
    dispatch (signed (if baseInf then inf else 0) neg) y = .answer
      (signed (if baseInf != y.msb then inf else 0) (if neg /\ oddValue y then true else false)) := by
  classical
  rw [<- odd_integer_decoder y hy]
  have bound := Nat.not_lt_of_ge (Nat.le_of_lt (finite_mag y hy))
  let x := signed (if baseInf then inf else 0) neg
  have hx : Ne x one /\ Not (inf.toNat < mag x) /\ (mag x = 0 <-> baseInf = false) /\
      (mag x = inf.toNat <-> baseInf = true) /\ x.msb = neg := by
    cases baseInf <;> cases neg <;> decide +kernel
  change dispatch x y = _
  simp only [dispatch, early, hx.1, hx.2.1, hx.2.2.1, hx.2.2.2.1, hx.2.2.2.2, yz, bound,
    or_self, reduceIte]
  cases baseInf <;> cases neg <;> cases y.msb <;> cases oddInteger y <;> simp

example : isInteger one = true /\ oddInteger one = true /\ isInteger (signed 0 true) = false /\
    oddInteger 0x4330000000000001 = true /\ oddInteger 0x4340000000000001 = false := by decide +kernel

end CCMath.Math.Power.Pow.SpecialCases
