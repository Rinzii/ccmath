/- SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception -/
import CCMath.FP.Rounding
import CCMath.Math.Power.Pow.ExactDyadic

namespace CCMath.Math.Power.Pow.FiniteFallback

open Lean.Grind CCMath.FP

/-- Search encoding indices. No approximation of the root is used. -/
def bisect (below : Nat -> Bool) : Nat -> Nat -> Nat -> Nat
  | 0, a, _ => a
  | fuel + 1, a, b =>
    if b <= a + 1 then a else
      let j := a + (b-a) / 2
      if below j then bisect below fuel j b else bisect below fuel a j

/-- A width of at most `2^fuel` suffices, including when the root is an endpoint. -/
theorem bisect_brackets (below : Nat -> Bool) (lower upper : Nat -> Prop)
    (splitAt : forall j, (below j = true -> lower j) /\ (below j = false -> upper j))
    (fuel a b : Nat) (hab : a < b) (width : b - a <= 2^fuel) (ha : lower a) (hb : upper b) :
    let i := bisect below fuel a b
    a <= i /\ i + 1 <= b /\ lower i /\ upper (i + 1) := by
  induction fuel generalizing a b with
  | zero =>
    simp only [Nat.pow_zero] at width
    have : b = a + 1 := by omega
    subst b; exact And.intro (Nat.le_refl _) (And.intro (Nat.le_refl _) (And.intro ha hb))
  | succ f ih =>
    rw [Nat.pow_succ] at width
    simp only [bisect]; split
    . next h => have : b = a + 1 := by omega
                subst b; exact And.intro (Nat.le_refl _) (And.intro (Nat.le_refl _) (And.intro ha hb))
    . next h =>
      let j := a + (b-a) / 2
      have laj : a < j := by dsimp [j]; omega
      have ljb : j < b := by dsimp [j]; omega
      cases hc : below j with
      | true =>
        have w : b - j <= 2^f := by dsimp [j]; omega
        let .intro h1 (.intro h2 (.intro h3 h4)) := ih j b ljb w ((splitAt j).1 hc) hb
        simpa only [show below (a+(b-a)/2) = true from hc, ite_true] using
          And.intro (Nat.le_trans (Nat.le_of_lt laj) h1) (And.intro h2 (And.intro h3 h4))
      | false =>
        have w : j - a <= 2^f := by dsimp [j]; omega
        let .intro h1 (.intro h2 (.intro h3 h4)) := ih a j laj w ha ((splitAt j).2 hc)
        simpa only [show below (a+(b-a)/2) = false from hc, Bool.false_eq_true, ite_false] using
          And.intro h1 (And.intro (Nat.le_trans h2 (Nat.le_of_lt ljb)) (And.intro h3 h4))

variable {R : Type} [Field R] [LE R] [LT R] [Std.LawfulOrderLT R] [Std.IsLinearOrder R] [OrderedRing R]

/-- Exact comparisons determine the adjacent cell, even when no rational root exists. -/
theorem power_brackets [DecidableLE R] (grid : Nat -> R) (x : R) (m k fuel a b : Nat)
    (hab : a < b) (width : b - a <= 2^fuel)
    (ha : (grid a)^(2^k : Nat) <= x^m) (hb : x^m <= (grid b)^(2^k : Nat)) :
    let i := bisect (fun j => decide ((grid j)^(2^k : Nat) <= x^m)) fuel a b
    a <= i /\ i + 1 <= b /\ (grid i)^(2^k : Nat) <= x^m /\ x^m <= (grid (i+1))^(2^k : Nat) := by
  apply bisect_brackets _ (fun j => (grid j)^(2^k : Nat) <= x^m) (fun j => x^m <= (grid j)^(2^k : Nat))
    _ fuel a b hab width ha hb
  intro j; simp; grind

/-- An in-range magnitude is bracketed on a nonnegative grid. For a negative exponent use
`1/x` as the base. Root existence is not assumed by the search, only by this interpretation. -/
theorem root_brackets [DecidableLE R] (grid : Nat -> R) {x r : R} {m k : Nat}
    (hr : IsDyadicPower x m k r) (hn : forall j, 0 <= grid j) (fuel a b : Nat)
    (hab : a < b) (width : b - a <= 2^fuel) (ha : grid a <= r) (hb : r <= grid b) :
    let i := bisect (fun j => decide ((grid j)^(2^k : Nat) <= x^m)) fuel a b
    a <= i /\ i + 1 <= b /\ grid i <= r /\ r <= grid (i+1) := by
  have cut (j : Nat) := dyadic_rounding_threshold hr (hn j)
  have h1 := (cut a).2
  have h2 := (cut b).1
  let .intro l (.intro u (.intro p q)) := power_brackets grid x m k fuel a b hab width (by grind) (by grind)
  refine And.intro l (And.intro u (And.intro ?_ ?_)) <;> grind

/-- `low`, `mid` and `high` are the powers of two adjacent magnitudes and their midpoint.
Compare each with the exact target; `i` is the lower magnitude's encoding index. -/
def select [DecidableEq R] [DecidableLT R] (mode : RoundingMode) (negative : Bool) (i : Nat)
    (low mid high target : R) : Nat :=
  if low = target then i else if high = target then i+1 else
    match mode with
    | .nearestEven => if mid < target \/ (mid = target /\ i % 2 = 1) then i+1 else i
    | .towardZero => i
    | .upward => if negative then i else i+1
    | .downward => if negative then i+1 else i

/-- Reference choice by distances in the ordered field, not by powers. A directed mode
keeps an exactly representable endpoint even when it points away from that endpoint. -/
def byDistance [DecidableEq R] [DecidableLT R] (mode : RoundingMode) (negative : Bool) (i : Nat)
    (lo hi r : R) : Nat :=
  match mode with
  | .nearestEven => if r-lo < hi-r \/ (r-lo = hi-r /\ i % 2 = 0) then i else i+1
  | .towardZero => if r = hi then i+1 else i
  | .upward => if negative then (if r = hi then i+1 else i) else (if r = lo then i else i+1)
  | .downward => if negative then (if r = lo then i else i+1) else (if r = hi then i+1 else i)

/-- This is a finite-cell theorem: zero and subnormal magnitudes are allowed, infinity is not. -/
theorem select_eq_byDistance [DecidableEq R] [DecidableLT R] (mode : RoundingMode) (negative : Bool)
    (i : Nat) {x lo hi r : R} {m k : Nat} (hr : IsDyadicPower x m k r)
    (hn : 0 <= lo) (hh : lo < hi) (hl : lo <= r) (hu : r <= hi) :
    select mode negative i (lo^(2^k : Nat)) (((lo+hi)/2)^(2^k : Nat)) (hi^(2^k : Nat)) (x^m) =
      byDistance mode negative i lo hi r := by
  have hlo := dyadic_rounding_threshold hr hn
  have hhi := dyadic_rounding_threshold hr (t := hi) (by grind)
  have he : (lo+hi)/2 * 2 = lo+hi := by grind
  have hmid := dyadic_rounding_threshold hr (t := (lo+hi)/2) (by grind)
  have hp := Nat.mod_lt i (by decide : 0 < 2)
  cases mode <;> cases negative <;> simp only [select, byDistance, Bool.false_eq_true, ite_false, ite_true] <;>
    split <;> (try split) <;> (try split) <;> (try split) <;> grind

/-- One exponent for the input mantissa and one for the midpoint mantissa, as in the
reciprocal comparator. This is a bound on its mathematical product, not a proof of BigInt.mul. -/
theorem reciprocal_product_fits {a b n d maxN maxD : Nat} (ha : a < 2^53) (hb : b < 2^54)
    (hn : 0 < n) (hd : 0 < d) (hn' : n <= maxN) (hd' : d <= maxD) :
    a^n * b^d < 2^((53*maxN + 54*maxD + 63)/64*64) := by
  have aa := Nat.pow_lt_pow_left ha (Nat.ne_of_gt hn)
  have bb := Nat.pow_lt_pow_left hb (Nat.ne_of_gt hd)
  have p := Nat.mul_lt_mul_of_lt_of_le aa (Nat.le_of_lt bb) (Nat.pow_pos (Nat.two_pow_pos _) : 0 < (2^54)^d)
  rw [<- Nat.pow_mul, <- Nat.pow_mul, <- Nat.pow_add] at p
  exact Nat.lt_of_lt_of_le p (Nat.pow_le_pow_right (by decide) (by omega))

end CCMath.Math.Power.Pow.FiniteFallback
