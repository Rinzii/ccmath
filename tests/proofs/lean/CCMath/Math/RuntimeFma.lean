-- Copyright (c) CCMath contributors
-- SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

namespace CCMath.Math.RuntimeFma

-- Measure the signed significand in units of the least subnormal.
private def units (m e emin : Int) : Int := m * 2 ^ (e - emin).toNat

private theorem grid (m e emin : Int) (k : Nat) (h : k <= (e - emin).toNat) :
    Dvd.dvd ((2 : Int) ^ k) (units m e emin) := by
  apply Int.dvd_mul_of_dvd_right
  rw [<- Int.natAbs_dvd_natAbs, Int.natAbs_pow, Int.natAbs_pow]
  exact Nat.pow_dvd_pow _ h

-- Since d >= k, both terms are multiples of 2^(2*k) even if they nearly cancel.
private theorem separation (x y z : Int) (k d : Nat) (hk : k <= d)
    (hx : Dvd.dvd ((2 : Int) ^ k) x) (hy : Dvd.dvd ((2 : Int) ^ k) y) (hz : Dvd.dvd ((2 : Int) ^ k) z) :
    let s := x * y + z * 2 ^ d
    s = 0 \/ 2 ^ (k + k) <= s.natAbs := by
  intro s
  have hd : Dvd.dvd ((2 : Int) ^ k) (2 ^ d) := by
    rw [<- Int.natAbs_dvd_natAbs, Int.natAbs_pow, Int.natAbs_pow]
    exact Nat.pow_dvd_pow _ hk
  have h : Dvd.dvd ((2 : Int) ^ (k + k)) s := by
    rw [Int.pow_add]
    exact Int.dvd_add (Int.mul_dvd_mul hx hy) (Int.mul_dvd_mul hz hd)
  by_cases zero : s = 0
  . exact Or.inl zero
  . right
    apply Nat.le_of_dvd (Int.natAbs_pos.mpr zero)
    rw [<- Int.natAbs_dvd_natAbs, Int.natAbs_pow] at h
    exact h

-- Binary32 has 2^23 subnormal units per least normal and 2^149 per one.
theorem binary32 (a b c ea eb ec : Int) (ha : -40 <= ea) (hb : -40 <= eb) (hc : -40 <= ec) :
    let s := units a ea (-126) * units b eb (-126) + units c ec (-126) * 2 ^ 149
    s = 0 \/ 2 ^ (149 + 23) <= s.natAbs := by
  exact separation _ _ _ 86 149 (by decide) (grid _ _ _ _ (by omega))
    (grid _ _ _ _ (by omega)) (grid _ _ _ _ (by omega))

-- Binary64 has 2^52 subnormal units per least normal and 2^1074 per one.
set_option exponentiation.threshold 1126 in
theorem binary64 (a b c ea eb ec : Int) (ha : -459 <= ea) (hb : -459 <= eb) (hc : -459 <= ec) :
    let s := units a ea (-1022) * units b eb (-1022) + units c ec (-1022) * 2 ^ 1074
    s = 0 \/ 2 ^ (1074 + 52) <= s.natAbs := by
  exact separation _ _ _ 563 1074 (by decide) (grid _ _ _ _ (by omega))
    (grid _ _ _ _ (by omega)) (grid _ _ _ _ (by omega))

-- If we discard any nonzero bits, we force y odd to keep it off the even grid.
def oddBound (x y d : Int) : Prop :=
  x = y*d \/ (y%2 = 1 /\ y*d-d < x /\ x < y*d+d)

theorem roundOdd (q r d : Int) (lo : 0 <= r) (hi : r < d) :
    oddBound (q*d+r) (if r = 0 then q else q+(1-q%2)) d := by
  by_cases h : r = 0
  . simp [oddBound, h]
  right
  simp only [h, reduceIte]
  have parity : q%2 = 0 \/ q%2 = 1 := by omega
  rcases parity with eq|eq
  . rw [eq, Int.sub_zero, Int.add_mul, Int.one_mul]
    omega
  . rw [eq, Int.sub_self, Int.add_zero]
    omega

theorem changeSign {x y d : Int} (p : oddBound x y d) :
    oddBound (-x) (-y) d := by
  unfold oddBound at *
  rw [Int.neg_mul]
  omega

theorem addEven {x y d : Int} (p : oddBound x y d) (z : Int) (even : z%2 = 0) :
    oddBound (x+z*d) (y+z) d := by
  unfold oddBound at *
  rw [Int.add_mul]
  omega

-- An opposite-sign tail borrows one unit before the last shift.
theorem subtractSticky (a b r d : Int) (lo : 0 < r) (hi : r < d) :
    a*d-(b*d+r) = (a-b-1)*d+(d-r) /\ 0 < d-r /\ d-r < d := by
  simp only [Int.sub_mul, Int.one_mul]
  omega

-- Comparisons with grid points and midpoints determine all four rounding directions.
theorem sameSide {x y d : Int} (p : oddBound x y d) (pos : 0 < d)
    (g : Int) (even : g%2 = 0) :
    (x < g*d <-> y < g) /\ (x = g*d <-> y = g) /\ (g*d < x <-> g < y) := by
  rcases Int.lt_trichotomy y g with lt|eq|gt
  . have h := Int.mul_le_mul_of_nonneg_right (show y+1 <= g by omega) (Int.le_of_lt pos)
    rw [Int.add_mul, Int.one_mul] at h
    unfold oddBound at p
    omega
  . subst g
    unfold oddBound at p
    omega
  . have h := Int.mul_le_mul_of_nonneg_right (show g <= y-1 by omega) (Int.le_of_lt pos)
    rw [Int.sub_mul, Int.one_mul] at h
    unfold oddBound at p
    omega

end CCMath.Math.RuntimeFma
