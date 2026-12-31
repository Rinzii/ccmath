-- Copyright (c) CCMath contributors
-- SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

namespace CCMath.Math.Remainder

-- In fmod_impl.hpp, n is the aligned dividend in units of the divisor's least significant bit.

-- Discarding log2 b bits avoids a double-word divide. The retained divisor must exceed the exact quotient.
theorem highQuotient (n d b : Nat) (hb : 0 < b) (hd : 0 < d) (hn : n < d * (d / b)) :
    let q := n / d
    let h := (n / b) / (d / b)
    q <= h /\ h <= q + 1 := by
  intro q h
  let a := d / b
  have ha : 0 < a := by
    by_cases h' : 0 < a
    . exact h'
    have hz : d / b = 0 := Nat.eq_zero_of_not_pos h'
    rw [hz, Nat.mul_zero] at hn
    omega
  have hq : q < a := (Nat.div_lt_iff_lt_mul hd).2 (by rw [Nat.mul_comm]; exact hn)
  have lo : b*a <= d := Nat.mul_div_le d b
  have hi : d < b*(a+1) := by
    rw [Nat.mul_add, Nat.mul_one]
    have e : b*a + d % b = d := Nat.div_add_mod _ _
    have r := Nat.mod_lt d hb
    omega
  constructor
  . apply (Nat.le_div_iff_mul_le ha).2
    apply (Nat.le_div_iff_mul_le hb).2
    calc
      q*a*b = b*a*q := by ac_rfl
      _ <= d*q := Nat.mul_le_mul_right q lo
      _ <= n := Nat.mul_div_le n d
  . suffices h < (q+1)+1 from Nat.le_of_lt_succ this
    apply (Nat.div_lt_iff_lt_mul ha).2
    apply (Nat.div_lt_iff_lt_mul hb).2
    calc
      n < d * (q+1) := by
        rw [Nat.mul_add, Nat.mul_one]
        have e : d*q + n % d = n := Nat.div_add_mod _ _
        have r := Nat.mod_lt n hd
        omega
      _ <= b*(a+1)*(q+1) := Nat.mul_le_mul_right _ (Nat.le_of_lt hi)
      _ = b*(a*(q+1)+(q+1)) := by rw [Nat.mul_assoc, Nat.add_mul, Nat.one_mul]
      _ <= b*(a*(q+1)+a) := Nat.mul_le_mul_left b (Nat.add_le_add_left (Nat.succ_le_of_lt hq) _)
      _ = ((q+1)+1)*a*b := by rw [Nat.add_mul (q+1) 1, Nat.one_mul, Nat.mul_comm (q+1), Nat.mul_comm]

-- An overestimate leaves r-d in the low word. Its sign bit selects the correction.
theorem correctHigh (r d q h half : Nat) (hr : r < d) (hd : d <= half)
    (lo : q <= h) (hi : h <= q + 1) :
    let v := if h = q then r else 2*half + r - d
    let k := if v < half then 0 else 1
    h-k = q /\ (v + k*d) % (2*half) = r := by
  have hw : r < 2*half := by omega
  by_cases e : h = q
  . simp [e, show r < half by omega, Nat.mod_eq_of_lt hw]
  . have hv : Not (2*half+r-d < half) := by omega
    simp only [e, reduceIte, hv, Nat.one_mul]
    constructor
    . omega
    . rw [Nat.sub_add_cancel (by omega : d <= 2*half+r), Nat.add_mod_left, Nat.mod_eq_of_lt hw]

-- The aligned numerator must stay below the scale, 2^64 for narrow words or 2^(128 - chunk) for wide ones.
theorem reciprocal (n d scale : Nat) (hd : 0 < d) (hn : n < scale) :
    let inv := (scale - 1) / d
    let q := n * inv / scale
    d * q <= n /\ n < d * (q + 2) := by
  intro inv q
  have hs : 0 < scale := by omega
  have e : d * inv + (scale - 1) % d = scale - 1 := Nat.div_add_mod _ _
  have m := Nat.mod_lt (scale - 1) hd
  have f : scale * q + (n * inv) % scale = n * inv := Nat.div_add_mod _ _
  have l := Nat.mod_lt (n * inv) hs
  constructor
  . apply Nat.le_of_mul_le_mul_left _ hs
    calc
      scale * (d * q) = d * (scale * q) := by ac_rfl
      _ <= d * (n * inv) := Nat.mul_le_mul_left d (by omega)
      _ = (d * inv) * n := by ac_rfl
      _ <= scale * n := Nat.mul_le_mul_right n (by omega)
  . apply Nat.lt_of_mul_lt_mul_left
    calc
      scale * n <= (d * inv + d) * n := Nat.mul_le_mul_right n (by omega)
      _ = d * (n * inv + n) := by rw [Nat.add_mul, Nat.mul_add]; ac_rfl
      _ < d * (scale * (q + 2)) := Nat.mul_lt_mul_of_pos_left (by rw [Nat.mul_add, Nat.mul_two]; omega) hd
      _ = scale * (d * (q + 2)) := by ac_rfl

-- A word large enough for 2*d preserves the provisional remainder across unsigned wraparound.
theorem correctOnce (n d q w : Nat) (hlo : d*q <= n) (hhi : n < d*(q+2)) (hw : 2*d <= w) :
    let r := (n - d*q) % w
    (if r >= d then r - d else r) = n % d := by
  intro r
  rw [Nat.mul_add, Nat.mul_two] at hhi
  have hr : r = n - d*q := Nat.mod_eq_of_lt (by omega)
  have hrem : (n - d*q) % d = n % d := by
    calc
      _ = (n - d*q + d*q) % d := (Nat.add_mul_mod_self_left _ _ _).symm
      _ = n % d := by rw [Nat.sub_add_cancel hlo]
  rw [<- hrem, <- hr]
  split
  . rw [Nat.mod_eq_sub_mod (by omega), Nat.mod_eq_of_lt (by omega)]
  . rw [Nat.mod_eq_of_lt (by omega)]

-- A partial shift by log2 A discards log2(B/A) low quotient bits from a full word.
theorem partialWord (u B v A lo : Nat) (hA : 0 < A) (hB : 0 < B) (h : A*lo = B) :
    (u + u*v/B) / lo = u * A * (B+v) / (B*B) := by
  calc
    _ = (u*(B+v)/B)/lo := by
      rw [Nat.mul_add, Nat.add_comm (u*B), Nat.add_mul_div_right _ _ hB, Nat.add_comm]
    _ = u*(B+v)/(B*lo) := Nat.div_div_eq_div_mul _ _ _
    _ = (A*(u*(B+v)))/(A*(B*lo)) := (Nat.mul_div_mul_left _ _ hA).symm
    _ = _ := by
      rw [show A*(B*lo) = B*B by rw [<- Nat.mul_assoc, Nat.mul_comm A, Nat.mul_assoc, h]]
      congr 1
      ac_rfl

theorem wrappedSubtract (n m w : Nat) (h : m <= n) (hw : n - m < w) :
    (n % w + w - m % w) % w = n - m := by
  have hp : 0 < w := by omega
  have hm := Nat.mod_lt m hp
  have hn := Nat.mod_lt n hp
  have e : n % w = (m % w + (n - m)) % w := by
    conv => lhs; rw [<- Nat.add_sub_of_le h, Nat.add_mod]
    rw [Nat.mod_eq_of_lt hw]
  by_cases hlt : m % w + (n - m) < w
  . rw [Nat.mod_eq_of_lt hlt] at e
    rw [show n % w + w - m % w = n - m + w by omega, Nat.add_mod_right, Nat.mod_eq_of_lt hw]
  . have red : (m % w + (n - m)) % w = m % w + (n - m) - w := by
      exact (Nat.mod_eq_sub_mod (Nat.le_of_not_lt hlt)).trans (Nat.mod_eq_of_lt (by omega))
    rw [red] at e
    rw [show n % w + w - m % w = n - m by omega, Nat.mod_eq_of_lt hw]

-- The loop preserves congruence modulo d for fmod and 8*d for remquo.
theorem step (r n modulus k : Nat) (h : r % modulus = n % modulus) :
    (r <<< k) % modulus = (n <<< k) % modulus := by
  rw [Nat.shiftLeft_eq, Nat.shiftLeft_eq, Nat.mul_mod, h, <- Nat.mul_mod]

def reduce (modulus : Nat) : List Nat -> Nat -> Nat
  | [], r => r
  | k :: ks, r => reduce modulus ks ((r <<< k) % modulus)

theorem chunks (modulus : Nat) (ks : List Nat) (r : Nat) :
    reduce modulus ks r % modulus = (r <<< ks.sum) % modulus := by
  induction ks generalizing r with
  | nil => simp [reduce]
  | cons k ks ih =>
    rw [reduce, ih, step _ (r <<< k) modulus _ (Nat.mod_mod _ _)]
    simp only [List.sum_cons, Nat.shiftLeft_eq, Nat.pow_add, Nat.mul_assoc]

-- The chunk must leave room for p significand bits and the retained quotient bits.
theorem fits (r p retained k width : Nat) (hr : r < 2 ^ (p + retained))
    (hk : p + retained + k <= width) : r <<< k < 2 ^ width := by
  rw [Nat.shiftLeft_eq]
  refine Nat.lt_of_lt_of_le (Nat.mul_lt_mul_of_pos_right hr (Nat.pow_pos (by decide : 0 < 2))) ?_
  rw [<- Nat.pow_add]
  exact Nat.pow_le_pow_right (by decide) hk

-- Equal exponents put the normalized significands within a factor of two.
theorem single (n d : Nat) (h : n < d + d) :
    (if n >= d then n - d else n) = n % d := by
  split
  . rw [Nat.mod_eq_sub_mod (by omega : d <= n), Nat.mod_eq_of_lt (by omega : n - d < d)]
  . exact (Nat.mod_eq_of_lt (by omega : n < d)).symm

theorem exhausted (r d gap : Nat) (h : r % d = 0) :
    (r <<< gap) % d = 0 := by
  rw [Nat.shiftLeft_eq, Nat.mul_mod, h, Nat.zero_mul, Nat.zero_mod]

-- Saving the last three shifts for remquo recovers the residue modulo 8*d after reducing the prefix modulo d.
theorem liftedShift (a d gap t : Nat) :
    ((a <<< gap) % d) <<< t = (a <<< (gap + t)) % (d * 2^t) := by
  rw [Nat.shiftLeft_eq, Nat.shiftLeft_eq, Nat.shiftLeft_eq, Nat.pow_add,
      <- Nat.mul_assoc, Nat.mul_mod_mul_right]

theorem squareBit (d f k bit : Nat) (h : f = 2^k % d) :
    (((f*f) % d) * 2^bit) % d = 2^(k*2+bit) % d := by
  have hx : (f*f) % d = (2^k * 2^k) % d := by rw [h, Nat.mod_mul_mod, Nat.mul_mod_mod]
  rw [hx, Nat.mod_mul_mod, Nat.pow_add, Nat.pow_mul, Nat.pow_two]

-- Subtracting the distance from d avoids overflow when doubling a full-width residue.
theorem doubleResidue (d f : Nat) (h : f < d) :
    (if f >= d - f then f - (d - f) else f + f) = f * 2 % d := by
  rw [Nat.mul_two, <- single (f + f) d (by omega)]
  split <;> split <;> omega

theorem applyFactor (d a k : Nat) :
    ((a % d) * (2^k % d)) % d = (a <<< k) % d := by
  rw [Nat.shiftLeft_eq, Nat.mod_mul_mod, Nat.mul_mod_mod]

private theorem parity (q : Nat) : q &&& 1 = q % 2 :=
  Nat.and_two_pow_sub_one_eq_mod q 1

private theorem lowBits (q : Nat) : q &&& 7 = q % 8 :=
  Nat.and_two_pow_sub_one_eq_mod q 3

-- The wide kernel compares r with d-r to avoid doubling r.
def increment (r d q : Nat) : Nat := if r * 2 + (q &&& 1) > d then 1 else 0

theorem sameTest (r d q : Nat) (h : r < d) :
    increment r d q = if r > d - r \/ (r = d - r /\ Ne (q &&& 1) 0) then 1 else 0 := by
  unfold increment
  rw [parity]
  split <;> split <;> omega

-- Reduction modulo 8*d preserves quotient parity and the low three rounded bits, including a carry from seven to zero.
theorem recover (n d : Nat) :
    let t := n % (d * 8)
    let inc := increment (n % d) d (n / d)
    t % d = n % d /\ increment (t % d) d (t / d) = inc /\
      ((t / d + inc) &&& 7) = ((n / d + inc) &&& 7) := by
  dsimp only
  rw [Nat.mod_mul_right_mod, Nat.mod_mul_right_div_self, lowBits, lowBits]
  unfold increment
  rw [parity, parity]
  have h : n / d % 8 % 2 = n / d % 2 := by omega
  rw [h]
  exact And.intro rfl (And.intro rfl (by omega))

theorem nearestEven (n d : Nat) (hd : 0 < d) :
    let q := n / d + increment (n % d) d (n / d)
    let distance := (n - d*q) + (d*q - n)
    distance * 2 <= d /\ (distance * 2 = d -> q % 2 = 0) := by
  have hr := Nat.mod_lt n hd
  have h := Nat.div_add_mod n d
  dsimp only [increment]
  rw [parity, Nat.mul_add]
  split <;> simp only [Nat.mul_one, Nat.mul_zero] <;> omega

-- Below one divisor the lower quotient is even, so an exact half stays put.
theorem smaller (n d : Nat) (h : n < d) :
    n / d = 0 /\ n % d = n /\
    increment (n % d) d (n / d) = if n * 2 > d then 1 else 0 := by
  simp only [Nat.div_eq_of_lt h, Nat.mod_eq_of_lt h, increment, parity]
  simp

-- Only a one-bit exponent gap requires comparing the significands.
theorem lowerExponent (a b u k : Nat) (ha : a < 2 * u) (hb : u <= b) (hk : 1 <= k) :
    a < b * 2 ^ k /\ (2 * a > b * 2 ^ k <-> k = 1 /\ a > b) := by
  by_cases h : k = 1
  . subst k
    simp only [Nat.pow_one, true_and, eq_self]
    constructor
    . omega
    . constructor <;> intro <;> omega
  . have hm : b * 4 <= b * 2 ^ k :=
      Nat.mul_le_mul_left b (Nat.pow_le_pow_right (by decide : 0 < 2) (by omega : 2 <= k))
    omega

-- At a one-bit gap with a > b, the difference 2*b-a fits even when 2*b overflows.
theorem adjacentDifference (a b u : Nat) (ha : a < 2*u) (hb : u <= b) (h : b < a) :
    a - b < b /\ 0 < b - (a - b) /\ b - (a - b) < b /\
      b - (a - b) + a = 2*b := by
  omega

-- Rounding toward zero can hide a value just above a half. The exact residual resolves the tie.
theorem directedDivision (r t d q : Nat) (hr : r < d) (ht : t <= r)
    (hh : d <= 2*r -> d <= 2*t) :
    let provisional := increment t d q
    let step := if 2*r > 2*(d*provisional) + d then 1 else 0
    provisional + step = increment r d q /\ 2*(d*provisional) <= 2*r + d := by
  dsimp only [increment]
  rw [parity]
  split <;> simp only [Nat.mul_one, Nat.mul_zero] <;> split <;> split <;> omega

-- A zero residue cannot overshoot, so the sign correction preserves signed zero.
theorem magnitude (r d q : Nat) (hr : r < d) :
    let m := if increment r d q = 1 then d - r else r
    m < d /\ 2 * m <= d /\ (m = 0 <-> r = 0) /\ (m = 0 -> increment r d q = 0) := by
  by_cases h : r * 2 + q % 2 > d <;> simp [increment, h] <;> omega

end CCMath.Math.Remainder
