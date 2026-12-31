/-
Copyright (c) Ian Pike
Copyright (c) CCMath contributors

CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
See LICENSE for more information.

SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
-/

import CCMath.FP.Rep

/-!
Integer-storage operations of FPStorage, FPRepSem and FPRepImpl in fp_bits.hpp.
These operations do not round, evaluate floating-point arithmetic or inspect exception flags.
The x87 cases distinguish the explicit integer bit from the fraction. Nothing here identifies
an arbitrary floating-point object representation with an unsigned integer.
-/

namespace CCMath.FP.FPBits

inductive Format where
  | binary32 | binary64 | x87 | x87x96 | binary128
  deriving DecidableEq, Repr

namespace Format

def layout : Format -> Layout
  | .binary32 => .binary32
  | .binary64 => .binary64
  | .x87 => .binary80
  | .x87x96 => .binary80x96
  | .binary128 => .binary128

def explicitBit : Format -> Bool
  | .x87 | .x87x96 => true
  | _ => false

theorem wellFormed (f : Format) : f.layout.WellFormed := by cases f <;> decide

end Format

abbrev Word (f : Format) := BitVec f.layout.storageLength

variable (f : Format)

def uintval (x : Word f) := x &&& f.layout.fpBitsMask
def setUintval (value : Word f) := uintval f value
def equal (x y : Word f) := uintval f x == uintval f y
def expBits (x : Word f) := x &&& f.layout.exponentMask
def sigBits (x : Word f) := x &&& f.layout.significandMask
def expSigBits (x : Word f) := Rep.abs f.layout x
def getMantissa (x : Word f) := x &&& f.layout.fractionMask
def sign (x : Word f) := Rep.isNeg f.layout x

def isPos (x : Word f) := !(sign f x)

def getBiasedExponent (x : Word f) := ((expBits f x >>> f.layout.significandLength).setWidth 16).toNat
def getExponent (x : Word f) : Int := getBiasedExponent f x - f.layout.exponentBias

def encodeExp (e : Nat) : Word f := (BitVec.ofNat _ e <<< f.layout.significandLength) &&& f.layout.exponentMask
def encodeSig (t : Word f) := t &&& f.layout.significandMask

def createValue (s : Bool) (e : Nat) (t : Word f) : Word f :=
  let mag := encodeExp f e ||| encodeSig f t
  if s then f.layout.signMask ||| mag else mag

def merge {w : Nat} (a b mask : BitVec w) := a ^^^ ((a ^^^ b) &&& mask)

def setBiasedExponent (x : Word f) (e : Nat) := merge x (encodeExp f e) f.layout.exponentMask
def setMantissa (x t : Word f) := merge x t f.layout.fractionMask
def setSignificand (x t : Word f) := merge x t f.layout.significandMask
def setSign (x : Word f) (s : Bool) := if sign f x != s then x ^^^ f.layout.signMask else x

def maxBiasedExponent := 2 ^ f.layout.exponentLength - 1
def msb : Word f := 1#f.layout.storageLength <<< (f.layout.significandLength - 1)
def explicitMask : Word f := 1#f.layout.storageLength <<< f.layout.fractionLength
/-- The C++ member exists only in the x87 specialization. -/
def getImplicitBit (x : Word f) := (x &&& explicitMask f) != 0
def setImplicitBit (x : Word f) (j : Bool) := if getImplicitBit f x != j then x ^^^ explicitMask f else x

private def leading : Word f := if f.explicitBit then msb f else 0
private def quietBit : Word f := if f.explicitBit then msb f >>> 1 else msb f

def zero (s := false) := createValue f s 0 0
def one (s := false) := createValue f s f.layout.exponentBias.toNat (leading f)
def minSubnormal (s := false) := createValue f s 0 1
def maxSubnormal (s := false) := createValue f s 0 (f.layout.significandMask ^^^ leading f)
def minNormal (s := false) := createValue f s 1 (leading f)
def maxNormal (s := false) := createValue f s (maxBiasedExponent f - 1) f.layout.significandMask
def inf (s := false) := createValue f s (maxBiasedExponent f) (leading f)

/-- Nonzero payloads pass through without first clearing the quiet bit or forcing a fraction bit. -/
def signalingNaN (s := false) (v : Word f := 0) :=
  createValue f s (maxBiasedExponent f) (leading f ||| (if v != 0 then v else quietBit f >>> 1))

def quietNaN (s := false) (v : Word f := 0) :=
  createValue f s (maxBiasedExponent f) (leading f ||| quietBit f ||| v)

def isZero (x : Word f) := expSigBits f x == 0
def isInf (x : Word f) := expSigBits f x == inf f

def isNaN (x : Word f) :=
  if f.explicitBit then
    if expBits f x == encodeExp f (maxBiasedExponent f) then !isInf f x
    else if expBits f x != encodeExp f 0 then (sigBits f x &&& encodeSig f (msb f)) == 0
    else false
  else decide (expSigBits f x > inf f)

def isQuietNaN (x : Word f) := decide (expSigBits f x >= quietNaN f)
def isSignalingNaN (x : Word f) := isNaN f x && !isQuietNaN f x

def isFinite (x : Word f) :=
  if f.explicitBit then !isInf f x && !isNaN f x else expBits f x != encodeExp f (maxBiasedExponent f)

def isInfOrNaN (x : Word f) := !isFinite f x

/-- The header tests E = 0, including both signed zeros and x87 pseudo-denormals. -/
def isSubnormal (x : Word f) := expBits f x == encodeExp f 0

def isNormal (x : Word f) :=
  if f.explicitBit then
    if expBits f x == encodeExp f 0 || expBits f x == encodeExp f (maxBiasedExponent f) then false
    else getImplicitBit f x
  else isFinite f x && !isSubnormal f x

def getExplicitExponent (x : Word f) :=
  let e := if isZero f x then 0 else getExponent f x
  if e == -f.layout.exponentBias then 1 - f.layout.exponentBias else e

def getExplicitMantissa (x : Word f) :=
  if f.explicitBit || isSubnormal f x then sigBits f x
  else (1#f.layout.storageLength <<< f.layout.significandLength) ||| sigBits f x

/-- This models the storage increment, not the mathematical successor toward positive infinity.
On x87 a carry out of an all-ones significand can produce an unnormal. -/
def rawIncrement (x : Word f) := x + 1

def stepMagnitude (x : Word f) (away : Bool) : Word f :=
  if !f.explicitBit then
    if away then rawIncrement f x else x - 1
  else
    let r := 2 ^ f.layout.fractionLength
    let t := (getMantissa f x).toNat
    let e := if getImplicitBit f x then max 1 (getBiasedExponent f x) else getBiasedExponent f x
    let (ex, frac) := if away then
      if t + 1 = r then (e + 1, 0) else (e, t + 1)
    else
      if t = 0 then ((e + maxBiasedExponent f) % (maxBiasedExponent f + 1), r - 1) else (e, t - 1)
    createValue f (sign f x) ex (BitVec.ofNat _ (frac + if ex = 0 then 0 else r))

def nextTowardInf (x : Word f) :=
  if isFinite f x then stepMagnitude f x true else x

abbrev E (x : Word f) := (fields f.layout x).biasedExponent.toNat
abbrev T (x : Word f) := (fields f.layout x).significand.toNat

private theorem signIndex_le : f.layout.exponentLength + f.layout.significandLength <= f.layout.storageLength :=
  Nat.le_of_lt f.wellFormed.signIndex_lt

private theorem sig_le : f.layout.significandLength <= f.layout.storageLength := by cases f <;> decide

private theorem pack_expSig (x : Word f) : expSigBits f x =
    ((fields f.layout x).biasedExponent ++ (fields f.layout x).significand).setWidth _ := by
  apply BitVec.eq_of_getLsbD_eq
  intro i hi
  simp only [expSigBits, Rep.getLsbD_abs f.wellFormed, BitVec.getLsbD_setWidth, hi,
    decide_true, Bool.true_and, BitVec.getLsbD_append, fields, BitVec.getLsbD_extractLsb',
    Nat.zero_add, Layout.signIndex]
  split <;> rename_i h
  . simp [h, show i < f.layout.exponentLength + f.layout.significandLength by omega]
  . rw [show f.layout.significandLength + (i - f.layout.significandLength) = i by omega]
    have hlt : i - f.layout.significandLength < f.layout.exponentLength <->
        i < f.layout.exponentLength + f.layout.significandLength := by omega
    by_cases hm : i < f.layout.exponentLength + f.layout.significandLength <;>
      simp [hlt, hm]

theorem expSigBits_toNat (x : Word f) : (expSigBits f x).toNat = E f x * 2 ^ f.layout.significandLength + T f x := by
  rw [pack_expSig, BitVec.toNat_setWidth_of_le (signIndex_le f), BitVec.toNat_append_eq_mul_add]

private theorem pack_exp (x : Word f) : expBits f x =
    ((fields f.layout x).biasedExponent ++ 0#f.layout.significandLength).setWidth _ := by
  apply BitVec.eq_of_getLsbD_eq
  intro i hi
  simp only [expBits, BitVec.getLsbD_and, Layout.getLsbD_exponentMask f.wellFormed,
    BitVec.getLsbD_setWidth, hi, decide_true, Bool.true_and, BitVec.getLsbD_append,
    fields, BitVec.getLsbD_extractLsb', BitVec.getLsbD_zero, Layout.signIndex]
  split <;> rename_i h
  . simp [Nat.not_le_of_lt h]
  . rw [show f.layout.significandLength + (i - f.layout.significandLength) = i by omega]
    have hlt : i - f.layout.significandLength < f.layout.exponentLength <->
        i < f.layout.exponentLength + f.layout.significandLength := by omega
    by_cases hm : i < f.layout.exponentLength + f.layout.significandLength <;>
      simp [hlt, hm, Nat.le_of_not_lt h]

theorem expBits_toNat (x : Word f) : (expBits f x).toNat = E f x * 2 ^ f.layout.significandLength := by
  rw [pack_exp, BitVec.toNat_setWidth_of_le (signIndex_le f), BitVec.toNat_append_eq_mul_add]
  rfl

theorem sigBits_eq (x : Word f) : sigBits f x = (fields f.layout x).significand.setWidth _ := by
  apply BitVec.eq_of_getLsbD_eq
  intro i hi
  simp only [sigBits, fields, BitVec.getLsbD_and, BitVec.getLsbD_extractLsb', BitVec.getLsbD_setWidth,
    Layout.getLsbD_significandMask f.wellFormed, hi, decide_true, Bool.true_and, Nat.zero_add, Bool.and_comm]

theorem sigBits_toNat (x : Word f) : (sigBits f x).toNat = T f x := by
  rw [sigBits_eq, BitVec.toNat_setWidth_of_le (sig_le f)]

theorem biasedExponent_eq (x : Word f) : getBiasedExponent f x = E f x := by
  have he := (fields f.layout x).biasedExponent.isLt
  change E f x < 2 ^ f.layout.exponentLength at he
  simp only [getBiasedExponent, BitVec.toNat_setWidth, BitVec.toNat_ushiftRight,
    Nat.shiftRight_eq_div_pow, expBits_toNat, Nat.mul_div_cancel _ (Nat.two_pow_pos _)]
  exact Nat.mod_eq_of_lt (Nat.lt_of_lt_of_le he (by cases f <;> decide))

theorem getLsbD_merge {w : Nat} (a b mask : BitVec w) (i : Nat) :
    (merge a b mask).getLsbD i = if mask.getLsbD i then b.getLsbD i else a.getLsbD i := by
  simp only [merge, BitVec.getLsbD_xor, BitVec.getLsbD_and]
  cases a.getLsbD i <;> cases b.getLsbD i <;> cases mask.getLsbD i <;> rfl

private theorem singleBit (w n i : Nat) (hn : n < w) :
    (1#w <<< n).getLsbD i = decide (i = n) := by
  simp only [BitVec.getLsbD_shiftLeft, BitVec.getLsbD_one]
  bool_omega

private theorem maskedBit {w : Nat} (x : BitVec w) (n : Nat) (hn : n < w) :
    (x &&& (1#w <<< n) != 0) = x.getLsbD n := by
  cases hb : x.getLsbD n
  . suffices x &&& (1#w <<< n) = 0#w by simp [this]
    apply BitVec.eq_of_getLsbD_eq
    intro i _
    simp only [BitVec.getLsbD_and, singleBit _ _ _ hn, BitVec.getLsbD_zero]
    by_cases hi : i = n <;> simp [hi, hb]
  . suffices Ne (x &&& (1#w <<< n)) 0#w by simp [this]
    intro z
    have hz := congrArg (fun v : BitVec w => v.getLsbD n) z
    simp only [BitVec.getLsbD_and, singleBit _ _ _ hn, hb, decide_true,
      Bool.and_self, BitVec.getLsbD_zero] at hz
    contradiction

private theorem x87bit (x : Word f) (h : f.explicitBit = true) :
    getImplicitBit f x = decide (T f x / 2 ^ f.layout.fractionLength = 1) := by
  have hlen : f.layout.significandLength = f.layout.fractionLength + 1 := by cases f <;> trivial
  have hsmall : f.layout.fractionLength < f.layout.storageLength := by cases f <;> decide
  have hbound := (fields f.layout x).significand.isLt
  change T f x < 2 ^ f.layout.significandLength at hbound
  rw [hlen, Nat.pow_succ] at hbound
  have hjlt : T f x / 2 ^ f.layout.fractionLength < 2 := (Nat.div_lt_iff_lt_mul (Nat.two_pow_pos _)).mpr (by omega)
  have hb := Nat.testBit_eq_decide_div_mod_eq (x := T f x) (i := f.layout.fractionLength)
  rw [Nat.mod_eq_of_lt hjlt] at hb
  rw [getImplicitBit, explicitMask, maskedBit _ _ hsmall, <- hb]
  change _ = (fields f.layout x).significand.getLsbD _
  simp only [fields, BitVec.getLsbD_extractLsb', Nat.zero_add, show f.layout.fractionLength < f.layout.significandLength by omega,
    decide_true, Bool.true_and]

private theorem msbTest (x : Word f) (h : f.explicitBit = true) :
    ((sigBits f x &&& encodeSig f (msb f)) == 0) = !(getImplicitBit f x) := by
  have hm : f.layout.significandMask &&& encodeSig f (msb f) = explicitMask f := by cases f <;> first | contradiction | decide +kernel
  simp only [sigBits, BitVec.and_assoc, hm, getImplicitBit, bne, Bool.not_not]

private theorem beqNat {w : Nat} (a b : BitVec w) : (a == b) = decide (a.toNat = b.toNat) := by
  rw [Bool.eq_iff_iff]
  simp [BitVec.toNat_inj]

private theorem exp_inf : (encodeExp f (maxBiasedExponent f)).toNat = maxBiasedExponent f * 2 ^ f.layout.significandLength := by cases f <;> decide +kernel
private theorem exp_zero : (encodeExp f 0).toNat = 0 := by cases f <;> decide +kernel
private theorem inf_nat : (inf f).toNat = maxBiasedExponent f * 2 ^ f.layout.significandLength +
    (if f.explicitBit then 2 ^ f.layout.fractionLength else 0) := by cases f <;> decide +kernel
private theorem quiet_nat : (quietNaN f).toNat = (inf f).toNat + 2 ^ (f.layout.fractionLength - 1) := by cases f <;> decide +kernel

private def leadNat := if f.explicitBit then 2 ^ f.layout.fractionLength else 0

private theorem e_le (x : Word f) : E f x <= maxBiasedExponent f := by
  have h := (fields f.layout x).biasedExponent.isLt
  change E f x < 2 ^ f.layout.exponentLength at h
  unfold maxBiasedExponent
  omega

private theorem t_lt (x : Word f) : T f x < 2 ^ f.layout.significandLength := (fields f.layout x).significand.isLt

private theorem inf_fields (x : Word f) : isInf f x = decide (E f x = maxBiasedExponent f /\ T f x = leadNat f) := by
  have ht := t_lt f x
  rw [isInf, beqNat, expSigBits_toNat, inf_nat, decide_eq_decide]
  cases f <;> simp only [Format.layout, Format.explicitBit, Layout.binary32, Layout.binary64,
    Layout.binary80, Layout.binary80x96, Layout.binary128, leadNat, maxBiasedExponent, ite_true, ite_false,
    Bool.false_eq_true] at * <;> omega

private theorem zero_fields (x : Word f) : isZero f x = decide (E f x = 0 /\ T f x = 0) := by
  rw [isZero, beqNat, expSigBits_toNat, decide_eq_decide]
  simp [Nat.mul_eq_zero]

private theorem exp_tests (x : Word f) (e : Nat) (v : Word f)
    (h : v.toNat = e * 2 ^ f.layout.significandLength) : (expBits f x == v) = decide (E f x = e) := by
  rw [beqNat, expBits_toNat, h, decide_eq_decide]
  exact Nat.mul_right_cancel_iff (Nat.two_pow_pos _)

private theorem expZeroTest (x : Word f) : (expBits f x == encodeExp f 0) = decide (E f x = 0) :=
  exp_tests f x 0 _ (by rw [exp_zero, Nat.zero_mul])

private theorem expMaxTest (x : Word f) : (expBits f x == encodeExp f (maxBiasedExponent f)) = decide (E f x = maxBiasedExponent f) :=
  exp_tests f x _ _ (exp_inf f)

private theorem nan_fields (x : Word f) : isNaN f x =
    (if f.explicitBit then
       if E f x = maxBiasedExponent f then decide (Ne (T f x) (leadNat f))
       else decide (Ne (E f x) 0 /\ Ne (T f x / 2 ^ f.layout.fractionLength) 1)
     else decide (E f x = maxBiasedExponent f /\ Ne (T f x) 0)) := by
  by_cases hj : f.explicitBit = true
  . simp only [isNaN, hj, ite_true, expZeroTest, expMaxTest, bne, inf_fields, msbTest f x hj,
      x87bit f x hj, decide_eq_true_eq]
    by_cases he : E f x = maxBiasedExponent f <;> by_cases hz : E f x = 0 <;> simp_all
  . have ht := t_lt f x
    have he := e_le f x
    simp only [isNaN, ite_eq_right hj, gt_iff_lt, BitVec.lt_def, expSigBits_toNat, inf_nat, Nat.add_zero, decide_eq_decide]
    cases f <;> first | contradiction | (dsimp [Format.layout, Layout.binary32, Layout.binary64, Layout.binary128, maxBiasedExponent] at *; omega)

theorem subnormal_fields (x : Word f) : isSubnormal f x = decide (E f x = 0) := expZeroTest f x

private theorem quiet_fields (x : Word f) : isQuietNaN f x =
    decide (E f x = maxBiasedExponent f /\ T f x >= leadNat f + 2 ^ (f.layout.fractionLength - 1)) := by
  have ht := t_lt f x
  have he := e_le f x
  rw [isQuietNaN, decide_eq_decide, ge_iff_le, BitVec.le_def, expSigBits_toNat, quiet_nat, inf_nat]
  cases f <;> dsimp [leadNat, Format.explicitBit, Format.layout, Layout.binary32, Layout.binary64,
    Layout.binary80, Layout.binary80x96, Layout.binary128, maxBiasedExponent] at * <;> omega

/-- The eight Boolean predicates in FPRepSem. Their names are not a disjoint partition. -/
structure ClassTests where
  zero : Bool
  inf : Bool
  nan : Bool
  quiet : Bool
  signaling : Bool
  finite : Bool
  subnormal : Bool
  normal : Bool
  deriving DecidableEq, Repr

def observe (x : Word f) : ClassTests :=
  .mk (isZero f x) (isInf f x) (isNaN f x) (isQuietNaN f x) (isSignalingNaN f x)
    (isFinite f x) (isSubnormal f x) (isNormal f x)

def datum (x : Word f) := if f.explicitBit then decodeX87 f.layout x else decode f.layout x

/-- Unsupported x87 encodings are classified as signaling NaNs by the header, but the
reference decoder deliberately does not assign them a NaN payload. The biased exponent
distinguishes pseudo-denormals from their equal-valued normal encodings. -/
def decodedTests (e : Nat) : Magnitude -> ClassTests
  | .finite m _ => .mk (m == 0) false false false false true (e == 0) (e != 0)
  | .infinite => .mk false true false false false false false false
  | .nan p => let q := decide (2 ^ (f.layout.fractionLength - 1) <= p)
              .mk false false true q (!q) false false false
  | .unsupported => .mk false false true false true false false false

private def fieldTests (e t : Nat) : ClassTests :=
  let z := decide (e = 0 /\ t = 0)
  let i := decide (e = maxBiasedExponent f /\ t = leadNat f)
  let n := if f.explicitBit then
    if e = maxBiasedExponent f then decide (Ne t (leadNat f))
    else decide (Ne e 0 /\ Ne (t / 2 ^ f.layout.fractionLength) 1)
    else decide (e = maxBiasedExponent f /\ Ne t 0)
  let q := decide (e = maxBiasedExponent f /\ t >= leadNat f + 2 ^ (f.layout.fractionLength - 1))
  let fin := if f.explicitBit then !i && !n else !decide (e = maxBiasedExponent f)
  let sub := decide (e = 0)
  let norm := if f.explicitBit then
    if sub || decide (e = maxBiasedExponent f) then false else decide (t / 2 ^ f.layout.fractionLength = 1)
    else fin && !sub
  .mk z i n q (n && !q) fin sub norm

private theorem observe_fields (x : Word f) : observe f x = fieldTests f (E f x) (T f x) := by
  simp only [observe, fieldTests, isNormal, isSignalingNaN, isFinite, zero_fields, inf_fields,
    nan_fields, quiet_fields, subnormal_fields, bne, expZeroTest, expMaxTest]
  cases hj : f.explicitBit <;> simp [hj, x87bit f x]

private def mag (e t : Nat) := if f.explicitBit then x87Magnitude f.layout e t else interchangeMagnitude f.layout e t

private theorem fieldTests_decoded (e t : Nat) (ht : t < 2 ^ f.layout.significandLength) :
    fieldTests f e t = decodedTests f e (mag f e t) := by
  by_cases hmax : e = 2 ^ f.layout.exponentLength - 1 <;>
    by_cases hz : e = 0 <;> by_cases ht0 : t = 0 <;>
    by_cases hj : t / 2 ^ f.layout.fractionLength = 1 <;>
    by_cases hp : t % 2 ^ f.layout.fractionLength = 0 <;>
    simp only [mag, interchangeMagnitude, x87Magnitude, hmax, hz, ht0, hj, hp,
      ite_false, ite_true]
  all_goals cases f <;> dsimp +instances [fieldTests, mag, Format.explicitBit, Format.layout, Layout.binary32, Layout.binary64,
    Layout.binary80, Layout.binary80x96, Layout.binary128, leadNat, maxBiasedExponent, decodedTests] at *
  all_goals first | omega | simp_all [ClassTests.mk.injEq]
  all_goals repeat' apply And.intro
  all_goals first | rfl | omega | (rw [Bool.eq_iff_iff]; simp <;> omega) | (simp only [decide_eq_true_eq, decide_eq_false_iff_not, decide_eq_decide]; omega)

/-- For every storage word, including padding and all unsupported x87 encodings. -/
theorem observe_eq_decoded (x : Word f) : observe f x = decodedTests f (E f x) (datum f x).magnitude := by
  rw [observe_fields, fieldTests_decoded f _ _ (t_lt f x)]
  cases f <;> rfl

theorem isFinite_iff (x : Word f) : isFinite f x = true <-> exists m k, (datum f x).magnitude = .finite m k := by
  have h := congrArg ClassTests.finite (observe_eq_decoded f x)
  change isFinite f x = (decodedTests f _ _).finite at h
  rw [h]
  cases (datum f x).magnitude <;> simp [decodedTests]

theorem isInf_iff (x : Word f) : isInf f x = true <-> (datum f x).magnitude = .infinite := by
  have h := congrArg ClassTests.inf (observe_eq_decoded f x)
  change isInf f x = (decodedTests f _ _).inf at h
  rw [h]
  cases (datum f x).magnitude <;> simp [decodedTests]

theorem isNaN_iff (x : Word f) : isNaN f x = true <->
    (exists p, (datum f x).magnitude = .nan p) \/ (datum f x).magnitude = .unsupported := by
  have h := congrArg ClassTests.nan (observe_eq_decoded f x)
  change isNaN f x = (decodedTests f _ _).nan at h
  rw [h]
  cases (datum f x).magnitude <;> simp [decodedTests]

theorem explicitMantissa_fields (x : Word f) : (getExplicitMantissa f x).toNat =
    if f.explicitBit || decide (E f x = 0) then T f x else 2 ^ f.layout.significandLength + T f x := by
  simp only [getExplicitMantissa, subnormal_fields]
  split
  . exact sigBits_toNat f x
  . have high : ((1#f.layout.storageLength <<< f.layout.significandLength).toNat) = 2 ^ f.layout.significandLength := by
      cases f <;> decide +kernel
    change ((1#f.layout.storageLength <<< f.layout.significandLength) ||| sigBits f x).toNat = _
    rw [BitVec.toNat_or, high, sigBits_toNat, Nat.or_comm, Nat.or_two_pow_eq_add_of_lt (t_lt f x), Nat.add_comm]

theorem explicitExponent_fields (x : Word f) : getExplicitExponent f x =
    if E f x = 0 then (if T f x = 0 then 0 else 1 - f.layout.exponentBias)
    else (E f x : Int) - f.layout.exponentBias := by
  have hb : 0 < f.layout.exponentBias := by cases f <;> decide
  simp only [getExplicitExponent, getExponent, biasedExponent_eq, zero_fields]
  by_cases he : E f x = 0 <;> by_cases ht : T f x = 0 <;> simp [he, ht] <;> omega

/-- Finite nonzero data have exactly the decoded integer coefficient and binary scale. For zero
FPBits returns explicit exponent zero, whereas the decoder retains the subnormal scale. -/
theorem finite_components (x : Word f) (m : Nat) (k : Int)
    (h : (datum f x).magnitude = .finite m k) :
    (getExplicitMantissa f x).toNat = m /\
      (Ne m 0 -> getExplicitExponent f x - (f.layout.fractionLength : Int) = k) := by
  rw [explicitMantissa_fields, explicitExponent_fields]
  have hm : mag f (E f x) (T f x) = .finite m k := by cases f <;> exact h
  generalize E f x = e, T f x = t at hm |-
  by_cases hmax : e = 2 ^ f.layout.exponentLength - 1 <;> by_cases hz : e = 0 <;>
    by_cases hj : t / 2 ^ f.layout.fractionLength = 1 <;> by_cases hp : t % 2 ^ f.layout.fractionLength = 0 <;>
    by_cases ht : t = 0 <;> cases f <;>
    simp_all [mag, Format.explicitBit, Format.layout, interchangeMagnitude, x87Magnitude, Layout.binary32,
      Layout.binary64, Layout.binary80, Layout.binary80x96, Layout.binary128]

private theorem fields_of_bits (x : Word f) (s : Bool) (e : BitVec f.layout.exponentLength)
    (t : BitVec f.layout.significandLength) (hs : x.getLsbD f.layout.signIndex = s)
    (he : forall i, i < f.layout.exponentLength -> x.getLsbD (f.layout.significandLength + i) = e.getLsbD i)
    (ht : forall i, i < f.layout.significandLength -> x.getLsbD i = t.getLsbD i) :
    fields f.layout x = .mk s e t := by
  simp only [fields, Fields.mk.injEq]
  refine And.intro hs (And.intro (BitVec.eq_of_getLsbD_eq (fun i hi => ?_)) (BitVec.eq_of_getLsbD_eq (fun i hi => ?_)))
  . simpa only [BitVec.getLsbD_extractLsb', hi, decide_true, Bool.true_and] using he i hi
  . simpa only [BitVec.getLsbD_extractLsb', hi, decide_true, Bool.true_and, Nat.zero_add] using ht i hi

private theorem create_bit (s : Bool) (e : Nat) (t : Word f) (i : Nat) (hi : i < f.layout.storageLength) :
    (createValue f s e t).getLsbD i =
      if i = f.layout.signIndex then s else if i < f.layout.significandLength then t.getLsbD i
      else if i < f.layout.signIndex then e.testBit (i - f.layout.significandLength) else false := by
  have hw := f.wellFormed.signIndex_lt
  have hsig := sig_le f
  have hlo : f.layout.significandLength <= f.layout.signIndex := by simp [Layout.signIndex]
  cases s <;> simp only [createValue, encodeExp, encodeSig, Bool.false_eq_true, ite_false, ite_true,
    BitVec.getLsbD_or, BitVec.getLsbD_and, Layout.getLsbD_signMask f.wellFormed, Layout.getLsbD_exponentMask f.wellFormed,
    Layout.getLsbD_significandMask f.wellFormed, BitVec.getLsbD_shiftLeft, BitVec.getLsbD_ofNat]
  all_goals by_cases htop : i = f.layout.signIndex <;> by_cases hlow : i < f.layout.significandLength <;>
    by_cases hmid : i < f.layout.signIndex <;> first | omega | (simp [hi, htop, hlow, hmid, show i - f.layout.significandLength < f.layout.storageLength by omega] <;>
      simp_all)

/-- The exponent and significand of create_value are truncated, not validated or normalized. -/
theorem fields_createValue (s : Bool) (e : Nat) (t : Word f) :
    fields f.layout (createValue f s e t) = .mk s (BitVec.ofNat _ e) (t.setWidth _) := by
  apply fields_of_bits
  . simp [create_bit f s e t _ f.wellFormed.signIndex_lt]
  . intro i hi
    have hm : f.layout.significandLength + i < f.layout.signIndex := by simp only [Layout.signIndex]; omega
    have hw := f.wellFormed.signIndex_lt
    simp only [create_bit f s e t (f.layout.significandLength + i) (by omega), Nat.ne_of_lt hm, ite_false,
      show Not (f.layout.significandLength + i < f.layout.significandLength) by omega, hm, ite_true,
      Nat.add_sub_cancel_left, BitVec.getLsbD_ofNat, hi, decide_true, Bool.true_and]
  . intro i hi
    have hw := sig_le f
    have hm : i < f.layout.signIndex := by simp only [Layout.signIndex]; omega
    simp [create_bit f s e t i (by omega), Nat.ne_of_lt hm, hi]

private theorem getLsbD_setSign (x : Word f) (s : Bool) (i : Nat) :
    (setSign f x s).getLsbD i = if i = f.layout.signIndex then s else x.getLsbD i := by
  simp only [setSign, sign, Rep.isNeg_eq_sign f.wellFormed, fields]
  split <;> rename_i h <;> by_cases hi : i = f.layout.signIndex <;>
    simp_all [BitVec.getLsbD_xor, Layout.getLsbD_signMask f.wellFormed] <;>
    cases hb : x.getLsbD f.layout.signIndex <;> cases s <;> simp_all

theorem fields_setSign (x : Word f) (s : Bool) : fields f.layout (setSign f x s) = {fields f.layout x with sign := s} := by
  apply fields_of_bits
  . simp [getLsbD_setSign]
  . intro i hi
    have hm : f.layout.significandLength + i < f.layout.signIndex := by simp only [Layout.signIndex]; omega
    simp only [getLsbD_setSign, Nat.ne_of_lt hm, ite_false, fields, BitVec.getLsbD_extractLsb', hi, decide_true, Bool.true_and]
  . intro i hi
    have hm : i < f.layout.signIndex := by simp only [Layout.signIndex]; omega
    simp only [getLsbD_setSign, Nat.ne_of_lt hm, ite_false, fields, BitVec.getLsbD_extractLsb', hi, decide_true, Bool.true_and, Nat.zero_add]

theorem fields_uintval (x : Word f) : fields f.layout (uintval f x) = fields f.layout x := by
  apply fields_of_bits
  . have hi : f.layout.signIndex < f.layout.totalLength := by
      have := f.wellFormed.signLength_eq
      simp only [Layout.totalLength, Layout.signIndex]; omega
    simp only [uintval, BitVec.getLsbD_and, Layout.getLsbD_fpBitsMask f.wellFormed, hi, decide_true, Bool.and_true]
  . intro i hi
    have hm : f.layout.significandLength + i < f.layout.totalLength := by simp only [Layout.totalLength]; omega
    simp only [uintval, BitVec.getLsbD_extractLsb', BitVec.getLsbD_and, Layout.getLsbD_fpBitsMask f.wellFormed,
      hm, hi, decide_true, Bool.and_true, Bool.true_and]
  . intro i hi
    have hm : i < f.layout.totalLength := by simp only [Layout.totalLength]; omega
    simp only [uintval, BitVec.getLsbD_extractLsb', BitVec.getLsbD_and, Layout.getLsbD_fpBitsMask f.wellFormed,
      hm, hi, decide_true, Nat.zero_add, Bool.and_true, Bool.true_and]

theorem equal_iff_fields (x y : Word f) : equal f x y = true <-> fields f.layout x = fields f.layout y := by
  rw [equal, beq_iff_eq]
  constructor
  . intro h
    simpa only [fields_uintval] using congrArg (fields f.layout) h
  . intro h
    apply BitVec.eq_of_getLsbD_eq
    intro i _
    simp only [uintval, BitVec.getLsbD_and, Layout.getLsbD_fpBitsMask f.wellFormed]
    by_cases hi : i < f.layout.totalLength
    . rw [getLsbD_eq_of_fields_eq f.wellFormed h hi]
    . simp [hi]

theorem bit_setBiasedExponent (x : Word f) (e i : Nat) : (setBiasedExponent f x e).getLsbD i =
    if f.layout.significandLength <= i /\ i < f.layout.signIndex then e.testBit (i - f.layout.significandLength)
    else x.getLsbD i := by
  have hw := f.wellFormed.signIndex_lt
  simp only [setBiasedExponent, getLsbD_merge, Layout.getLsbD_exponentMask f.wellFormed, decide_eq_true_eq]
  split <;> rename_i h
  . simp only [encodeExp, BitVec.getLsbD_and, Layout.getLsbD_exponentMask f.wellFormed, h, decide_true, Bool.and_true,
      BitVec.getLsbD_shiftLeft, BitVec.getLsbD_ofNat, show i < f.layout.storageLength by omega, decide_true, Bool.true_and,
      show Not (i < f.layout.significandLength) by omega, decide_false, Bool.not_false,
      show i - f.layout.significandLength < f.layout.storageLength by omega]
    simp
  . rfl

theorem bit_setSignificand (x t : Word f) (i : Nat) : (setSignificand f x t).getLsbD i =
    if i < f.layout.significandLength then t.getLsbD i else x.getLsbD i := by
  simp only [setSignificand, getLsbD_merge, Layout.getLsbD_significandMask f.wellFormed, decide_eq_true_eq]

theorem bit_setMantissa (x t : Word f) (i : Nat) : (setMantissa f x t).getLsbD i =
    if i < f.layout.fractionLength then t.getLsbD i else x.getLsbD i := by
  have hw : f.layout.fractionLength <= f.layout.storageLength := by cases f <;> decide
  simp only [setMantissa, getLsbD_merge, Layout.fractionMask, getLsbD_maskTrailingOnes hw, decide_eq_true_eq]

/-- These signed constructors are checked against decoded magnitudes, not C++ names. -/
theorem standard_constants (s : Bool) :
    let p := f.layout.fractionLength
    let b := f.layout.exponentBias
    datum f (zero f s) = .mk s (.finite 0 (1-b-p)) /\
    datum f (one f s) = .mk s (.finite (2^p) (-(p : Int))) /\
    datum f (minSubnormal f s) = .mk s (.finite 1 (1-b-p)) /\
    datum f (maxSubnormal f s) = .mk s (.finite (2^p-1) (1-b-p)) /\
    datum f (minNormal f s) = .mk s (.finite (2^p) (1-b-p)) /\
    datum f (maxNormal f s) = .mk s (.finite (2^(p+1)-1) (b-p)) /\
    datum f (inf f s) = .mk s .infinite /\
    datum f (signalingNaN f s) = .mk s (.nan (2^(p-2))) /\
    datum f (quietNaN f s) = .mk s (.nan (2^(p-1))) := by cases f <;> cases s <;> decide +kernel

theorem x87_pseudo_denormal :
    datum .x87 0x8000000000000000#128 = datum .x87 (minNormal .x87) /\
    isSubnormal .x87 0x8000000000000000#128 = true /\ isNormal .x87 0x8000000000000000#128 = false := by decide +kernel

theorem x87_raw_carry_unnormal :
    rawIncrement .x87 0x3FFFFFFFFFFFFFFFFFFF#128 = 0x40000000000000000000#128 /\
    (datum .x87 0x40000000000000000000#128).magnitude = .unsupported := by constructor <;> rfl

theorem x87_binade_steps (s : Bool) :
    let below := createValue .x87 s 0x3fff 0xffffffffffffffff
    let two := createValue .x87 s 0x4000 0x8000000000000000
    nextTowardInf .x87 below = two /\ stepMagnitude .x87 two false = below /\
    datum .x87 two = .mk s (.finite (2^63) (-62)) := by cases s <;> decide +kernel

theorem x87_pseudo_denormal_steps (s : Bool) :
    let pseudo := createValue .x87 s 0 0x8000000000000000
    nextTowardInf .x87 pseudo = createValue .x87 s 1 0x8000000000000001 /\
    stepMagnitude .x87 pseudo false = maxSubnormal .x87 s := by cases s <;> decide +kernel

theorem signalingNaN_payload_can_encode_inf : signalingNaN .binary32 false 0x800000#32 = inf .binary32 := by decide +kernel

theorem sign_datum (x : Word f) : sign f x = (datum f x).negative := by
  rw [sign, Rep.isNeg_eq_sign f.wellFormed]
  cases f <;> rfl

/-- The returned fraction drops the explicit integer bit on x87. -/
theorem mantissa_fields (x : Word f) : (getMantissa f x).toNat = T f x % 2 ^ f.layout.fractionLength := by
  have hw : f.layout.fractionLength <= f.layout.storageLength := by cases f <;> decide
  have hl : f.layout.fractionLength <= f.layout.significandLength := by cases f <;> decide
  have h : getMantissa f x = ((fields f.layout x).significand.setWidth f.layout.fractionLength).setWidth _ := by
    apply BitVec.eq_of_getLsbD_eq
    intro i hi
    simp only [getMantissa, BitVec.getLsbD_and, Layout.fractionMask, getLsbD_maskTrailingOnes hw,
      fields, BitVec.getLsbD_setWidth, BitVec.getLsbD_extractLsb', hi, decide_true, Bool.true_and, Nat.zero_add]
    by_cases hb : i < f.layout.fractionLength
    . simp [hb, Nat.lt_of_lt_of_le hb hl]
    . simp [hb]
  rw [h, BitVec.toNat_setWidth_of_le hw, BitVec.toNat_setWidth]

theorem bit_setImplicitBit (x : Word f) (b : Bool) (i : Nat) (h : f.explicitBit = true) :
    (setImplicitBit f x b).getLsbD i = if i = f.layout.fractionLength then b else x.getLsbD i := by
  have hw : f.layout.fractionLength < f.layout.storageLength := by cases f <;> decide
  simp only [setImplicitBit, getImplicitBit, explicitMask, maskedBit _ _ hw]
  split <;> rename_i hb <;> by_cases hi : i = f.layout.fractionLength <;>
    simp_all [BitVec.getLsbD_xor, singleBit _ _ _ hw] <;>
    cases hc : x.getLsbD f.layout.fractionLength <;> cases b <;> simp_all

theorem datum_createValue (s : Bool) (e : Nat) (t : Word f) :
    let ex := e % 2 ^ f.layout.exponentLength
    let sig := t.toNat % 2 ^ f.layout.significandLength
    datum f (createValue f s e t) = .mk s (if f.explicitBit then x87Magnitude f.layout ex sig else interchangeMagnitude f.layout ex sig) := by
  simp only [datum, decodeX87, decode, decodeWith, fields_createValue, BitVec.toNat_ofNat, BitVec.toNat_setWidth]
  cases f.explicitBit <;> rfl

end CCMath.FP.FPBits
