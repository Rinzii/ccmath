y = 0x0.0f3p-1022;
reduced = 0x1.00000006bp-999 - 141398096 * y;
half = 0x0.0798p-1022;
@rn = float<ieee_64,ne>;
@ru = float<ieee_64,up>;
@rd = float<ieee_64,dn>;
@rz = float<ieee_64,zr>;
a = rn(rn(reduced) - rn(4 * y));
b = ru(ru(reduced) - ru(4 * y));
c = rd(rd(reduced) - rd(4 * y));
d = rz(rz(reduced) - rz(4 * y));
{ reduced - 4 * y >= 0 /\ reduced - 6 * y <= -1b-1074 /\
  a - half in [0,0] /\ b - half in [0,0] /\ c - half in [0,0] /\ d - half in [0,0] /\
  rn(a + a) - y in [0,0] /\ ru(b + b) - y in [0,0] /\
  rd(c + c) - y in [0,0] /\ rz(d + d) - y in [0,0] }
