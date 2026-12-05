@rnd = float<ieee_64, ne>;

# The float kernel evaluates the whole polynomial in binary64.
a0 = rnd(0x1p0);
a1 = rnd(0x1.62e42fefa39efp-7);
a2 = rnd(0x1.ebfbdff82a23ap-15);
a3 = rnd(0x1.c6b08d7076268p-23);
a4 = rnd(0x1.3b2ad33f8b48bp-31);
a5 = rnd(0x1.5d870c4d84445p-40);

x2 = rnd(x * x);
x2e = x * x;

m0 = rnd(x * a1);
m0e = x * a1;
d0 = rnd(m0 + a0);
d0e = m0e + a0;

m1 = rnd(x * a3);
m1e = x * a3;
d1 = rnd(m1 + a2);
d1e = m1e + a2;

m2 = rnd(x * a5);
m2e = x * a5;
d2 = rnd(m2 + a4);
d2e = m2e + a4;

h0 = rnd(x2 * d2);
h0e = x2e * d2e;
h1 = rnd(h0 + d1);
h1e = h0e + d1e;
h2 = rnd(x2 * h1);
h2e = x2e * h1e;
exp_eval = rnd(h2 + d0);
P = h2e + d0e;

{ x in [-0x1p-1, 0x1p-1] ->
  x2 - x2e in [-1b-56, 1b-56] /\
  d0 - d0e in [-257b-61, 257b-61] /\
  d1 - d1e in [-513b-77, 513b-77] /\
  d2 - d2e in [-1025b-94, 1025b-94] /\
  h0 - h0e in [-5893420242074279b-137, 5893420242074279b-137] /\
  h1 - h1e in [-36064161243965461b-122, 36064161243965461b-122] /\
  h2 - h2e in [-71419992251276287b-124, 71419992251276287b-124] /\
  exp_eval - P in [-577595370471038973b-111, 577595370471038973b-111] }
