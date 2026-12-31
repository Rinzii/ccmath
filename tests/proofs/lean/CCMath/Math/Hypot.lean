-- Copyright (c) CCMath contributors
-- SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

namespace CCMath.Math.Hypot

-- The high word counts whole units of the squared half-ulp.
theorem split (s d w : Nat) (hd : 0 < d) (hw : 0 < w) (ha : Dvd.dvd d w) :
    s * w / d = s / d * w + s % d * (w / d) := by
  cases ha
  rename_i m hm
  subst w
  have h : d * (s / d) + s % d = s := Nat.div_add_mod s d
  calc
    s * (d * m) / d = s * m := by
      rw [show s * (d * m) = d * (s * m) by ac_rfl, Nat.mul_div_cancel_left _ hd]
    _ = d * (s / d) * m + s % d * m := by rw [<- Nat.add_mul, h]
    _ = s / d * (d * m) + s % d * (d * m / d) := by
      rw [Nat.mul_div_cancel_left _ hd, Nat.mul_comm d (s/d), Nat.mul_assoc]

-- One discarded tail contributes to the sticky bit without carrying into the sum.
theorem oneLost (high low v w : Nat) (hv : 0 < v) (hl : low < v) :
    (high*v + low) / (w*v) = high / w := by
  rw [Nat.mul_comm w v, <- Nat.div_div_eq_div_mul, Nat.add_comm,
      Nat.add_mul_div_right _ _ hv, Nat.div_eq_of_lt hl, Nat.zero_add]

-- Each discarded tail is below a quarter unit with common denominator d.
theorem twoLost (a b d : Nat) (ha : 4*a < d) (hb : 4*b < d) :
    (a+b) / d = 0 := by
  exact Nat.div_eq_of_lt (by omega)

-- Doubling the unit divides the squared length by four. Bits lost from either word still contribute to inexact.
theorem carry (whole frac w : Nat) (hw : 0 < w) (hf : frac < w) :
    (whole*w + frac) / (4*w) = whole / 4 /\
    ((whole*w + frac) % (4*w) = 0 <-> whole % 4 = 0 /\ frac = 0) := by
  have q := oneLost whole frac w 4 hw hf
  refine And.intro q ?_
  rw [<- Nat.dvd_iff_mod_eq_zero, <- Nat.dvd_iff_mod_eq_zero]
  constructor
  . intro hd
    cases hd
    rename_i k h
    have hkw : Dvd.dvd w (whole*w + frac) := Exists.intro (4*k) (by rw [h]; ac_rfl)
    have hzero : frac = 0 := by
      have d : Dvd.dvd w frac := (Nat.dvd_add_iff_right (Nat.dvd_mul_left w whole)).mpr hkw
      exact (Nat.div_add_mod frac w).symm.trans (by
        rw [Nat.div_eq_of_lt hf, Nat.mod_eq_zero_of_dvd d, Nat.mul_zero])
    refine And.intro (Exists.intro k (Nat.eq_of_mul_eq_mul_right hw ?_)) hzero
    rw [hzero,Nat.add_zero] at h
    rw [h]
    ac_rfl
  . intro h
    cases h
    rename_i hd hzero
    cases hd
    rename_i k hk
    subst whole frac
    exact Exists.intro k (by rw [Nat.add_zero]; ac_rfl)

theorem squareStep (r b : Nat) :
    (r+b)*(r+b) = r*r + (2*r*b + b*b) := by
  simp only [Nat.mul_add,Nat.add_mul,Nat.mul_comm b r, Nat.two_mul]
  omega

-- The restoring step tries bit b with residual n - r^2.
theorem restoring (n z r b : Nat) (hn : r*r + z = n)
    (hi : n < (r+2*b)*(r+2*b)) :
    let trial := 2*r*b + b*b
    let take := decide (trial <= z)
    let q := if take then r+b else r
    let rem := if take then z-trial else z
    q*q + rem = n /\ n < (q+b)*(q+b) := by
  intro trial take q rem
  dsimp [rem,q,take,trial]
  have h := squareStep r b
  split
  . rw [show r+b+b = r+2*b by omega]
    rename_i hc
    simp only [decide_eq_true_eq] at hc
    omega
  . rename_i hc
    simp only [decide_eq_true_eq] at hc
    omega

theorem newton (n r x : Nat) (low : r*r <= n) (high : n < (r+1)*(r+1))
    (hx : r < x) :
    r <= (x + n/x)/2 /\ (x + n/x)/2 < x := by
  have hp : 0 < x := by omega
  have hstep : n < x*x := Nat.lt_of_lt_of_le high (Nat.mul_le_mul hx hx)
  have hquot : n/x < x := (Nat.div_lt_iff_lt_mul hp).2 hstep
  refine And.intro ?_ (by omega)
  have bound : x*(r+r) <= x*x + r*r := by
    cases Nat.exists_eq_add_of_le (Nat.le_of_lt hx)
    rename_i k hk
    rw [hk]
    simp only [Nat.add_mul,Nat.mul_add,Nat.mul_comm k r]
    omega
  by_cases h : x+n/x < r+r
  . have h1 := Nat.mul_le_mul_left x (show x+(n/x+1) <= r+r by omega)
    rw [Nat.mul_add x x] at h1
    have h2 : x * (n/x + 1) <= n := by omega
    have h3 : n/x + 1 <= n/x := (Nat.le_div_iff_mul_le hp).2 (by rw [Nat.mul_comm]; exact h2)
    omega
  . omega

theorem newtonStop (n r : Nat) (hr : 0 < r) (h : r*r <= n) :
    r <= (r + n/r)/2 := by
  have hq := (Nat.le_div_iff_mul_le hr).2 h
  omega

-- With c = a*b and b*b <= 2*c, the trial quotient can overshoot the low block by at most one.
private theorem shiftedSquare (c t : Nat) :
    (c+t)*(c+t) = c*c + 2*c*t + t*t := by
  rw [Nat.add_mul, Nat.mul_add, Nat.mul_add, Nat.mul_comm t c, Nat.two_mul,
      Nat.add_mul]
  omega

theorem blockEstimate (n c b q : Nat)
    (small : b*b <= 2*c) (above : n < (c+b)*(c+b))
    (lo : c*c + 2*c*q <= n) (hi : n < c*c + 2*c*(q+1)) :
    (c+q-1)*(c+q-1) <= n /\ n < (c+q+1)*(c+q+1) := by
  have bound : q <= b := by
    by_cases h : q <= b
    . exact h
    have step := Nat.mul_le_mul_left (2*c) (show b+1 <= q by omega)
    rw [Nat.mul_add, Nat.mul_one] at step
    rw [shiftedSquare] at above
    omega
  constructor
  . cases q with
    | zero =>
      have le : c+0-1 <= c := by omega
      exact Nat.le_trans (Nat.mul_le_mul le le) (by omega)
    | succ t =>
      rw [show c+t.succ-1 = c+t by omega, shiftedSquare]
      have lt : t <= b := by omega
      have sq := Nat.mul_le_mul lt lt
      rw [Nat.mul_succ] at lo
      omega
  . rw [Nat.add_assoc, shiftedSquare]
    omega

-- Shifting the residual first limits the division to a half-width numerator.
theorem blockDivide (r b a : Nat) :
    r/(2*b)/a = r/(2*(a*b)) := by
  rw [Nat.div_div_eq_div_mul, Nat.mul_assoc, Nat.mul_comm b a]

-- In half-ulp units, an odd root needs the residual and sticky bit to distinguish a tie from a larger value.
theorem midpoint (n r w : Nat) (low : r*r*w <= n) (high : n < (r+1)*(r+1)*w) :
    let q := r/2
    (r%2 = 0 -> n < (2*q+1)*(2*q+1)*w) /\
    (r%2 = 1 -> (2*q+1)*(2*q+1)*w <= n /\
        (n = (2*q+1)*(2*q+1)*w <-> n = r*r*w)) := by
  intro q
  constructor
  . intro h
    rw [show 2*q = r by omega]
    exact high
  . intro h
    rw [show 2*q+1 = r by omega]
    exact And.intro low Iff.rfl

-- At the normal boundary the tininess test compares the exact square with (r+1/2)^2 in squared half-subnormal ulps.
theorem quarterBoundary (r s : Nat) :
    4*(r*r+s) < (2*r+1)*(2*r+1) <-> s <= r := by
  simp only [Nat.add_mul, Nat.mul_add, Nat.one_mul, Nat.mul_one, Nat.mul_assoc,
             Nat.mul_left_comm r 2]
  omega

end CCMath.Math.Hypot
