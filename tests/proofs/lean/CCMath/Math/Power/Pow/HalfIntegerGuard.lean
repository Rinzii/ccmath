/-
Copyright (c) Ian Pike
Copyright (c) CCMath contributors

CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
See LICENSE for more information.

SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
-/

/- An exponent of either sign is integral when its magnitude in units of 2^-1074 is divisible by unit. -/
namespace PowHalfGuard

def unit : Nat := 2 ^ 1074
def maxFinite : Nat := (2 ^ 53 - 1) * 2 ^ 2045

def fractionalHalf (n : Nat) : Bool := decide (2 * n % unit = 0 /\ Ne (n % unit) 0)

def exactSpec (n : Nat) : Bool := fractionalHalf n && decide (2 * n <= 2048 * unit)

def checkedDouble (n : Nat) : Option Nat :=
  if 2 * n <= maxFinite then some (2 * n) else none

def eager (n : Nat) : Option Bool :=
  (checkedDouble n).map fun d => decide (d % unit = 0 /\ Ne (n % unit) 0 /\ d <= 2048 * unit)

def guarded (n : Nat) : Option Bool :=
  if n <= 1024 * unit /\ Ne (n % unit) 0 then
    (checkedDouble n).map fun d => decide (d % unit = 0)
  else some false

theorem cutoff (n : Nat) : 2 * n <= 2048 * unit <-> n <= 1024 * unit := by omega

theorem bounded_double_fits (n : Nat) (h : n <= 1024 * unit) : 2 * n <= maxFinite := by
  have room : 2048 * unit <= maxFinite := by decide +kernel

  exact Nat.le_trans ((cutoff n).2 h) room

theorem guarded_eq_spec (n : Nat) : guarded n = some (exactSpec n) := by
  by_cases h : n <= 1024 * unit
  . by_cases integral : n % unit = 0 <;>
      simp [guarded, checkedDouble, exactSpec, fractionalHalf, h, integral,
        bounded_double_fits n h, (cutoff n).2 h]

  . have h' : Not (2 * n <= 2048 * unit) := fun hn => h ((cutoff n).1 hn)

    simp [guarded, exactSpec, h, h']

theorem same_when_eager_returns (n : Nat) (b : Bool) (h : eager n = some b) : guarded n = some b := by
  rw [guarded_eq_spec]
  by_cases fits : 2 * n <= maxFinite <;> simp [eager, checkedDouble, fits] at h

  simp [exactSpec, fractionalHalf, <- h, Bool.and_assoc]

theorem max_witness : eager maxFinite = none /\ guarded maxFinite = some false /\ maxFinite % (2 * unit) = 0 := by decide +kernel

theorem boundary_witness : guarded (2047 * (unit / 2)) = some true /\ guarded (1024 * unit) = some false /\ guarded (2049 * (unit / 2)) = some false := by decide +kernel

end PowHalfGuard
