/-
Copyright (c) Ian Pike
Copyright (c) CCMath contributors

CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
See LICENSE for more information.

SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
-/

import CCMath.FP.FPBits

open CCMath.FP CCMath.FP.FPBits

private def limbs (n : Nat) := s!"{n / 2^64} {n % 2^64}"

private def rows (f : Format) (tag : Nat) : IO Nat := do
  let r := 2 ^ f.layout.fractionLength
  let j := if f.explicitBit then r else 0
  let q := r / 2
  let m := maxBiasedExponent f
  let mut count := 0
  -- The expected columns come from the imported model, not a second copy of the C++ predicates.
  for s in [false, true] do
    for e in [0, 1, 2, f.layout.exponentBias.toNat, m - 1, m] do
      for t in ([0, 1, q-1, q, q+1, r-1, j, j+1, j+q-1, j+q, j+r-1] : List Nat).eraseDups do
        for pad in (if f.explicitBit then [0, 1] else [0]) do
          let n := pad * 2 ^ f.layout.totalLength + s.toNat * 2 ^ f.layout.signIndex + e * 2 ^ f.layout.significandLength + t
          let x := BitVec.ofNat _ n
          let emit := fun (op : String) (a v : Nat) => IO.println s!"{tag} {op} {limbs n} {limbs a} {limbs v}"
          let c := observe f x
          let flags := [c.zero, c.inf, c.nan, c.quiet, c.signaling, c.finite, c.subnormal, c.normal,
            sign f x, isPos f x, isInfOrNaN f x].zipIdx.foldl (fun z (b, k) => z + b.toNat * 2^k) 0
          let fixed := [("flags", flags), ("uint", (uintval f x).toNat), ("biased", getBiasedExponent f x),
            ("exp", (BitVec.ofInt 32 (getExponent f x)).toNat),
            ("explicit_exp", (BitVec.ofInt 32 (getExplicitExponent f x)).toNat),
            ("mant", (getMantissa f x).toNat), ("explicit_mant", (getExplicitMantissa f x).toNat),
            ("abs", (Rep.abs f.layout x).toNat), ("next", (uintval f (nextTowardInf f x)).toNat),
            ("zero", (zero f s).toNat),
            ("one", (one f s).toNat), ("min_sub", (minSubnormal f s).toNat), ("max_sub", (maxSubnormal f s).toNat),
            ("min_norm", (minNormal f s).toNat), ("max_norm", (maxNormal f s).toNat), ("inf", (inf f s).toNat)]
          for (op, v) in fixed do emit op 0 v
          count := count + fixed.length

          if (c.finite && !c.zero) || c.inf then
            emit "inward" 0 (uintval f (stepMagnitude f x false)).toNat
            count := count + 1

          for b in [false, true] do emit "set_sign" b.toNat (uintval f (setSign f x b)).toNat
          count := count + 2
          -- Mix retained and discarded bits, including nonzero payloads outside the fraction.
          for a in [0, t, q, r, (uintval f x).toNat, 2 ^ f.layout.significandLength + 3, (2 ^ f.layout.storageLength - 1)] do
            let v := BitVec.ofNat _ a
            let ops := [("compare", BitVec.ofNat _ ((equal f x v).toNat + 2 * (!(equal f x v)).toNat)),
              ("set_uint", setUintval f v), ("set_mant", uintval f (setMantissa f x v)),
              ("set_sig", uintval f (setSignificand f x v)), ("set_exp", uintval f (setBiasedExponent f x a)),
              ("create", createValue f s a x), ("qnan", quietNaN f s v), ("snan", signalingNaN f s v)]
            for (op, w) in ops do emit op a w.toNat
            count := count + ops.length
          if f.explicitBit then
            emit "j" 0 (getImplicitBit f x).toNat
            for b in [false, true] do emit "set_j" b.toNat (uintval f (setImplicitBit f x b)).toNat
            count := count + 3
  return count

def main : IO Unit := do
  let mut total := 0
  for (f, n) in [(Format.binary32, 32), (.binary64, 64), (.x87, 80), (.binary128, 128)] do
    total := total + (<- rows f n)
  IO.println s!"end {total}"
