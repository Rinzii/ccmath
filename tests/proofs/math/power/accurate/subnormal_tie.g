# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
# The accurate fallback produced this pair for the operands in subnormal_reference.sollya.
@rn = float<ieee_64,ne>;
@trunc = int<zr>;
@ceil = int<up>;
h=1b-563; l=0x1.4924827e84a97p-617;
hi=rn(h*1b562); lo=rn(l*1b562); units=trunc(rn(hi+lo));
offset=rn(units-hi); upper=rn(offset+0.5);

# For this even candidate and |lo-upper| < 1, ceil(lo-upper) is 1 exactly when lo > upper.
step=ceil(lo-upper); rounded=rn((units+step)*1b-1074); correct=rn((h+l)*1b-512);
{ units in [0,0] /\ upper in [0,0] /\ lo-upper in [1b-55,1b-54] /\ step in [1,1] /\
  rounded-correct in [0,0] /\ correct in [1b-1074,1b-1074] }
