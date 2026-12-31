namespace CCMath.Math.BoundaryCases

namespace PowlX87

private def oddInteger (binade : Nat) (significand : BitVec 64) : Bool :=
  decide (binade + significand.ctz.toNat = 63)

private def twiceMagnitude (binade : Nat) (significand : BitVec 64) : Nat :=
  significand.toNat * 2^(binade - 62)

private def checkParity (binade : Nat) (significand : BitVec 64) (twice : Nat) (odd : Bool) : Bool :=
  twiceMagnitude binade significand == twice &&
  (twice % 4 == 2) == odd && oddInteger binade significand == odd

theorem exponent_magnitudes_near_two_to_63 :
    checkParity 62 0xfffffffffffffffe (2^64 - 2) true /\
    checkParity 62 0xffffffffffffffff (2^64 - 1) false /\
    checkParity 63 0x8000000000000000 (2^64) false /\
    checkParity 63 0x8000000000000001 (2^64 + 2) true := by decide +kernel

end PowlX87

namespace RemainderBinary64

private def ulp : Int := 2^23
private def dividend : Int := 0x100000006b0000 * ulp
private def divisor : Int := 0x0f30000000000
private def half : Int := 0x0798000000000

private def nearestEven (x q : Int) : Prop :=
  let distance := 2 * (x - divisor * q).natAbs
  distance < divisor \/ (distance = divisor /\ q % 2 = 0)

theorem exact_tie : 2 * dividend = 282796201 * divisor /\ divisor = 2 * half := by
  decide +kernel

theorem quotient_and_remainder (x q : Int) :
    (x = dividend - ulp -> (nearestEven x q <-> q = 141398100 /\ x - divisor * q = half - ulp)) /\
    (x = dividend -> (nearestEven x q <-> q = 141398100 /\ x - divisor * q = half)) /\
    (x = dividend + ulp -> (nearestEven x q <-> q = 141398101 /\ x - divisor * q = ulp - half)) /\
    (x = dividend + divisor -> (nearestEven x q <-> q = 141398102 /\ x - divisor * q = -half)) := by
  simp only [nearestEven, dividend, ulp, divisor, half]
  omega

end RemainderBinary64

end CCMath.Math.BoundaryCases
