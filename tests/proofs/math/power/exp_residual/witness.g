# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
# With x=8 the log table reduction is exact. Rounding the high product to a
# half integer discards a positive low word. The second case also shifts by 2^15.
@rn = float<ieee_64,ne>;
@integer = int<ne>;
y = 0x1.aaaaaaaaaaaabp-7; v = rn(64*y)*3; h = rn(v); l = rn(v-h);
a = 0x1.5556aaaaaaaabp+7; w = rn(64*a)*3; j = rn(w); s = rn(j-32768); t = rn(w-j);
z = rn(rn(h-integer(h))+l);
d = rn(s-integer(s)); hi = rn(d+t); lo = rn(t-rn(hi-d));
b = 0x1.5558aaaaaaaabp+8; x = rn(64*b)*3; k = rn(x); u = rn(k-32768); r = rn(x-k);
q = rn(u-integer(u)); bh = rn(q+r); bl = rn(r-rn(bh-q));
{ h in [2.5,2.5] /\ z in [0x1.0000000000001p-1,0x1.0000000000001p-1] /\
  s in [0.5,0.5] /\ hi in [0x1.0000000004p-1,0x1.0000000004p-1] /\ lo in [0,0] /\
  u in [32770.5,32770.5] /\ bh in [0x1.0000000008p-1,0x1.0000000008p-1] /\ bl in [0,0] }
