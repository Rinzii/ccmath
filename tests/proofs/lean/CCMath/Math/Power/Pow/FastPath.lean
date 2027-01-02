/-
Copyright (c) Ian Pike
Copyright (c) CCMath contributors

CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
See LICENSE for more information.

SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
-/

/-! Ziv's test in pow_fast_reconstruct uses LLVM libc's endpoint sums (https://doi.org/10.1145/114697.116813). Monotone rounding maps the exact unscaled value to the common rounded endpoint whenever the two sums enclose it. -/

namespace CCMath.Math.Power.Pow

section RoundingTest

variable {R F : Type} [LE R] [LE F] [Std.IsPartialOrder F]

theorem round_eq_of_bracket (rnd : R -> F) (mono : forall a b : R, a <= b -> rnd a <= rnd b)
    {lo t hi : R} (hlo : lo <= t) (hhi : t <= hi) (h : rnd lo = rnd hi) : rnd t = rnd hi := by
  apply Std.IsPartialOrder.le_antisymm
  . exact mono t hi hhi
  . rw [<- h]
    exact mono lo t hlo

end RoundingTest

section ScaledRounding

variable {R : Type} [LE R] [LT R] [Std.LawfulOrderLT R] [Std.IsLinearOrder R]

theorem scaled_nearest_of_interior (fine coarse : R -> R)
    (mono : forall a b, a <= b -> fine a <= fine b)
    {x lo hi : R} (fixLo : fine lo = lo) (fixHi : fine hi = hi)
    (inside : lo < fine x /\ fine x < hi)
    (cell : forall a b, lo < a -> a < hi -> lo < b -> b < hi -> coarse a = coarse b) :
    coarse x = coarse (fine x) := by
  have left : lo < x := by
    have := mono x lo
    grind
  have right : x < hi := by
    have := mono hi x
    grind
  exact cell x (fine x) left right inside.1 inside.2

omit [LT R] [Std.LawfulOrderLT R] in
theorem scaled_directed (fine coarse : R -> R)
    (mono : forall a b, a <= b -> fine a <= fine b)
    (ordered : forall a b, a <= b -> coarse a <= coarse b)
    {x : R} (fixed : fine (coarse x) = coarse x) (idem : coarse (coarse x) = coarse x)
    (direction : (x <= fine x /\ x <= coarse x) \/ (fine x <= x /\ coarse x <= x)) :
    coarse x = coarse (fine x) := by
  rcases direction with h | h <;> cases h <;> rename_i hx hc
  . have h := mono x (coarse x) hc
    rw [fixed] at h
    exact ((round_eq_of_bracket coarse ordered hx h idem.symm).trans idem).symm
  . have h := mono (coarse x) x hc
    rw [fixed] at h
    exact (round_eq_of_bracket coarse ordered h hx idem).symm

end ScaledRounding

section Bracket

variable {R : Type} [Lean.Grind.Field R] [LE R] [LT R] [Std.LawfulOrderLT R] [Std.IsLinearOrder R]
  [Lean.Grind.OrderedRing R]

/-- The rounded values a and b of l - err and l + err must still enclose l - e and l + e. -/
theorem bracket_of_error (t h l a b e : R) (herr1 : t - (h + l) <= e) (herr2 : -e <= t - (h + l))
    (ha : a <= l - e) (hb : l + e <= b) : h + a <= t /\ t <= h + b := by
  constructor <;> grind

variable {F : Type} [LE F] [Std.IsPartialOrder F]

theorem fast_result_correct (rnd : R -> F) (mono : forall a b : R, a <= b -> rnd a <= rnd b)
    (t h l a b e : R) (herr1 : t - (h + l) <= e) (herr2 : -e <= t - (h + l))
    (ha : a <= l - e) (hb : l + e <= b) (accept : rnd (h + a) = rnd (h + b)) :
    rnd t = rnd (h + b) := by
  have hbr := bracket_of_error t h l a b e herr1 herr2 ha hb
  exact round_eq_of_bracket rnd mono hbr.1 hbr.2 accept

/-- For negative r_hi the signed allowance r_hi * eps reverses the endpoints. -/
theorem fast_result_correct_neg (rnd : R -> F) (mono : forall a b : R, a <= b -> rnd a <= rnd b)
    (t h l a b e : R) (herr1 : t - (h + l) <= e) (herr2 : -e <= t - (h + l))
    (ha : l + e <= a) (hb : b <= l - e) (accept : rnd (h + a) = rnd (h + b)) :
    rnd t = rnd (h + b) := by
  have hbr := bracket_of_error t h l b a e herr1 herr2 hb ha
  exact (round_eq_of_bracket rnd mono hbr.1 hbr.2 accept.symm).trans accept

end Bracket

theorem tangent_factor_bounds :
    (2^24 : Nat)^10 < 2 * (2^24 - 1)^10 /\ (2^24 + 1 : Nat)^6 < 2 * (2^24)^6 := by
  decide +kernel

section Identities

variable {R : Type} [Lean.Grind.CommRing R]

/-- The paired log2 coefficients give the Horner polynomial used in Sollya. -/
theorem log_poly_shape (dx C1 C2 C3 C4 C5 C6 : R) :
    (dx * C2 + C1) + dx * dx * ((dx * C4 + C3) + dx * dx * (dx * C6 + C5)) =
      C1 + dx * (C2 + dx * (C3 + dx * (C4 + dx * (C5 + dx * C6)))) := by
  grind

/-- d1 and d2 are the Fast2Sum errors in pow_kernel. Gappa bounds the low-word error dG. The final additions contribute d3. -/
theorem log2_assembly (ex hi mid lo C0 dx p h0 l0 A H Lw lop H2 L2 L2' d1 dG d2 d3 : R)
    (hprod : h0 + l0 = C0 * dx) (hA : A = ex + hi) (hsum1 : H + Lw = A + h0 + d1)
    (hlop : lop = dx * dx * p + (l0 + mid) + dG) (hsum2 : H2 + L2 = H + lop + d2)
    (hlow : L2' = L2 + (Lw + lo) + d3) :
    H2 + L2' = ex + hi + mid + lo + C0 * dx + dx * dx * p + (d1 + dG + d2 + d3) := by
  grind

/-- Range reduction splits 64 y log2(x) into the integer hm and residual z + zl. -/
theorem exponent_split (y6 H2 L2' Th Tl0 Tl hm lo6hi z zl d4 d5 : R)
    (hprod : Th + Tl0 = y6 * H2) (hTl : Tl = y6 * L2' + Tl0 + d4) (hlo6 : lo6hi = Th - hm)
    (hz : z + zl = lo6hi + Tl + d5) :
    hm + (z + zl) = y6 * (H2 + L2') + (d4 + d5) := by
  grind

theorem compensated_horner_step (x l b q c k m e t1 t2 h t w f g : R) :
    h + g - ((c + k) + (x + l) * (b + q)) =
      (g - (w + f)) + (f - (k + t2)) + (w - (m - t)) - (t - (h - c)) +
      (t2 - (l * b + t1)) + (t1 - (x * q + e)) + (e - (x * b - m)) - l * q := by
  grind

theorem scale_pair (h l s p r : R) (hs : s * r = 1) :
    (h * s + l * s) * (p * r) = (h + l) * p := by
  grind

theorem near_one_assembly (y6 u s l kh tail h e low a b dt di do' dn target : R)
    (hs : s + l = y6 * u) (hh : h + e = s * kh)
    (ht : kh + tail = target + dt)
    (hl : low = s * tail + (l * kh + e + di) + do')
    (hn : a + b = h + low + dn) :
    a + b - y6 * u * target = s * dt - l * (target - kh) + di + do' + dn := by
  grind

theorem exp_poly_shape (z K2 K3 K4 K5 K6 : R) :
    z * z * (z * z * (z * z * K6 + (z * K5 + K4)) + (z * K3 + K2)) =
      z * z * (K2 + z * (K3 + z * (K4 + z * (K5 + z * K6)))) := by
  grind

/-- The Gappa error terms on the left sum to the reconstruction error of sh + rl. -/
theorem exp_reconstruction (Eh El z zl K1h K1l wh wl0 pvM sM s ph pl sh sl t1 t2 tail rl : R)
    (hw : wl0 = -(wh - K1h * z)) (hp : pl = -(ph - Eh * wh))
    (hsM : sM = z * z * pvM + (K1h * zl + (K1l * z + wl0))) :
    (rl - (sl + tail)) + (tail - (t1 + t2)) + (t1 - (Eh * s + pl)) + (t2 - (El * wh + El))
        + (sl - (-(sh - (Eh + ph)))) + Eh * (s - sM)
        + El * ((wh - K1h * z) - K1l * z - (K1h + K1l) * zl - z * z * pvM) - Eh * K1l * zl
      = (sh + rl) - (Eh + El) * (1 + (K1h + K1l) * (z + zl) + z * z * pvM) := by
  grind

theorem tail_unfused (x y c m t : R) : (t - (m + c)) + (m - x * y) = t - (x * y + c) := by
  grind

end Identities

end CCMath.Math.Power.Pow
