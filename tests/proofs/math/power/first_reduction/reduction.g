# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

@ne = float<ieee_64,ne>;
@up = float<ieee_64,up>;
@dn = float<ieee_64,dn>;
@zr = float<ieee_64,zr>;

# c is the left edge of the mantissa bucket. cd is the compensation stored in CD.
d = r*m-1;
cd = r*c-1;
f = r*(m-c);

# FastTwoSum need not be exact under directed rounding (Jeannerod and Zimmermann, doi:10.1109/ARITH64983.2025.00030). Here d is a multiple of 2^-60.
h_ne = ne(1+d);
t_ne = ne(h_ne-1);
l_ne = ne(d-t_ne);
h_up = up(1+d);
t_up = up(h_up-1);
l_up = up(d-t_up);
h_dn = dn(1+d);
t_dn = dn(h_dn-1);
l_dn = dn(d-t_dn);
h_zr = zr(1+d);
t_zr = zr(h_zr-1);
l_zr = zr(d-t_zr);

# The upper endpoints are 2^-7 - 2^-52 and 2^-7 - 2^-60 on their respective grids.
{ @FIX(m,-52) /\ @FIX(c,-7) /\ @FIX(r,-8) /\
  m in [1,2] /\ c in [1,2] /\ r in [0.5,1] /\
  m-c in [0,35184372088831b-52] /\ d in [-1b-8,9007199254740991b-60] ->
  ne(m-c) - (m-c) in [0,0] /\
  ne(f) - f in [0,0] /\
  ne(d) - d in [0,0] /\
  ne(ne(f) + cd) - d in [0,0] /\
  h_ne+l_ne-(1+d) in [0,0] /\
  up(m-c) - (m-c) in [0,0] /\
  up(f) - f in [0,0] /\
  up(d) - d in [0,0] /\
  up(up(f) + cd) - d in [0,0] /\
  h_up+l_up-(1+d) in [0,0] /\
  dn(m-c) - (m-c) in [0,0] /\
  dn(f) - f in [0,0] /\
  dn(d) - d in [0,0] /\
  dn(dn(f) + cd) - d in [0,0] /\
  h_dn+l_dn-(1+d) in [0,0] /\
  zr(m-c) - (m-c) in [0,0] /\
  zr(f) - f in [0,0] /\
  zr(d) - d in [0,0] /\
  zr(zr(f) + cd) - d in [0,0] /\
  h_zr+l_zr-(1+d) in [0,0] }

h_ne+l_ne-(1+d) -> (h_ne-1-t_ne)+(l_ne-(d-t_ne));
d-t_ne -> ((1+d)-h_ne)+(h_ne-1-t_ne);
h_up+l_up-(1+d) -> (h_up-1-t_up)+(l_up-(d-t_up));
d-t_up -> ((1+d)-h_up)+(h_up-1-t_up);
h_dn+l_dn-(1+d) -> (h_dn-1-t_dn)+(l_dn-(d-t_dn));
d-t_dn -> ((1+d)-h_dn)+(h_dn-1-t_dn);
h_zr+l_zr-(1+d) -> (h_zr-1-t_zr)+(l_zr-(d-t_zr));
d-t_zr -> ((1+d)-h_zr)+(h_zr-1-t_zr);
f + cd -> d;
