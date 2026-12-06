# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
# The fast gate allows the uncontracted Dekker route in round-to-nearest.
# Bound its computed residual, including subnormal inputs; exactness is not required.
@rnd = float<ieee_64,ne>;
x = rnd(xx); y = rnd(yy); h = rnd(x*y);
xa = rnd(134217729*x); xb = rnd(x-xa); xh = rnd(xa+xb); xl = rnd(x-xh);
ya = rnd(134217729*y); yb = rnd(y-ya); yh = rnd(ya+yb); yl = rnd(y-yh);
m = rnd(xh*yh); t1 = rnd(m-h);
m2 = rnd(xh*yl); t2 = rnd(m2+t1);
m3 = rnd(xl*yh); t3 = rnd(m3+t2);
m4 = rnd(xl*yl); lo = rnd(m4+t3);

{ x in [-32768,32768] /\ y in [-1076,1076] /\ h in [-32768,32768] -> lo in [-1b-35,1b-35] }

xa+xb -> x+(xb-(x-xa));
ya+yb -> y+(yb-(y-ya));
x-xh -> -((xh-(xa+xb))+(xb-(x-xa)));
y-yh -> -((yh-(ya+yb))+(yb-(y-ya)));
xh*yh -> x*y - ((x-xh)*y+xh*(y-yh));
m-h -> (m-xh*yh) - ((x-xh)*y+xh*(y-yh)) - (h-x*y);
m4+t3 -> (x*y-h) + (m-xh*yh) + (t1-(m-h)) + (m2-xh*yl) + (t2-(m2+t1))
       + (m3-xl*yh) + (t3-(m3+t2)) + (m4-xl*yl)
       + (xl-(x-xh))*(yh+yl) + (yl-(y-yh))*x;
