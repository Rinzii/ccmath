@rnd = float<ieee_64, ne>;

# Reconstruction adds the constant term separately.
a1 = rnd(0x1.62e42fefa39efp-7);
a2 = rnd(0x1.ebfbdff82a23ap-15);
a3 = rnd(0x1.c6b08d7076268p-23);
a4 = rnd(0x1.3b2ad33f8b48bp-31);
a5 = rnd(0x1.5d870c4d84445p-40);

x2 = rnd(x * x);
x2e = x * x;

m0 = rnd(x * a2);
m0e = x * a2;
d0 = rnd(m0 + a1);
d0e = m0e + a1;

m1 = rnd(x * a4);
m1e = x * a4;
d1 = rnd(m1 + a3);
d1e = m1e + a3;

h0 = rnd(x2 * a5);
h0e = x2e * a5;
h1 = rnd(h0 + d1);
h1e = h0e + d1e;
h2 = rnd(x2 * h1);
h2e = x2e * h1e;
exp_eval = rnd(h2 + d0);
P = h2e + d0e;

{ x in [-0x1p-1, 0x1p-1] ->
  x2 - x2e in [-1b-56, 1b-56] /\
  d0 - d0e in [-513b-69, 513b-69] /\
  d1 - d1e in [-513b-85, 513b-85] /\
  h0 - h0e in [-15156152616109125b-148, 15156152616109125b-148] /\
  h1 - h1e in [-288512313657493937b-133, 288512313657493937b-133] /\
  h2 - h2e in [-560784715382587265b-135, 560784715382587265b-135] /\
  exp_eval - P in [-577027980704685549b-118, 577027980704685549b-118] }
