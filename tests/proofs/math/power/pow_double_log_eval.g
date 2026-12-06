@rnd = float<ieee_64, ne>;

# The log kernel adds the linear term after evaluating the polynomial in x squared.
a0 = rnd(0x1.71547652b82fep0);
a1 = rnd(-0x1.71547652b82e7p-1);
a2 = rnd(0x1.ec709dc3b1fd5p-2);
a3 = rnd(-0x1.7154766124215p-2);
a4 = rnd(0x1.2776bd90259d8p-2);
a5 = rnd(-0x1.ec586c6f3d311p-3);
a6 = rnd(0x1.9c4775eccf524p-3);

x2 = rnd(x * x);
x2e = x * x;

m0 = rnd(x * a2);
m0e = x * a2;
c0 = rnd(m0 + a1);
c0e = m0e + a1;

m1 = rnd(x * a4);
m1e = x * a4;
c1 = rnd(m1 + a3);
c1e = m1e + a3;

m2 = rnd(x * a6);
m2e = x * a6;
c2 = rnd(m2 + a5);
c2e = m2e + a5;

h0 = rnd(x2 * c2);
h0e = x2e * c2e;
h1 = rnd(h0 + c1);
h1e = h0e + c1e;
h2 = rnd(x2 * h1);
h2e = x2e * h1e;
h3 = rnd(h2 + c0);
h3e = h2e + c0e;
h4 = rnd(x2 * h3);
h4e = x2e * h3e;
log_eval = rnd(h4 + x * a0);
P = h4e + x * a0;

{ x in [-0x1p-8, 0x1p-7] ->
  x2 - x2e in [-1b-68, 1b-68] /\
  c0 - c0e in [-257b-62, 257b-62] /\
  c1 - c1e in [-129b-62, 129b-62] /\
  c2 - c2e in [-129b-63, 129b-63] /\
  h0 - h0e in [-13387265408061443b-122, 13387265408061443b-122] /\
  h1 - h1e in [-578738699119858857b-113, 578738699119858857b-113] /\
  h2 - h2e in [-1075541560839878441b-127, 1075541560839878441b-127] /\
  h3 - h3e in [-36101217195867233b-108, 36101217195867233b-108] /\
  h4 - h4e in [-537155963485289135b-125, 537155963485289135b-125] /\
  log_eval - P in [-584853814232881131b-119, 584853814232881131b-119] }
