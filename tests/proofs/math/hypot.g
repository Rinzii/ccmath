# Copyright (c) CCMath contributors
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
#
# x is the largest scaled magnitude. u and v bound binary32 sums of squares, h and k the binary64 and widened sums.
@fne = float<ieee_32,ne>;
@fup = float<ieee_32,up>;
@fdn = float<ieee_32,dn>;
@fzr = float<ieee_32,zr>;
@dne = float<ieee_64,ne>;
@dup = float<ieee_64,up>;
@ddn = float<ieee_64,dn>;
@dzr = float<ieee_64,zr>;

{ x in [1,2] /\ y in [0,2] /\ z in [0,2] /\
  u in [1b-32,1b32] /\ v in [0,1b32] /\ w in [0,1b32] /\
  h in [1b-256,1b256] /\ k in [0,1b256] /\ t in [0,1b256] ->
  fne(fne(x*x) + fne(y*y)) in [1,12] /\
  fne(fne(fne(x*x) + fne(y*y)) + fne(z*z)) in [1,12] /\
  fne(fne(fne(x*x) + fne(y*y)) + z*z) in [1,12] /\
  fne(x*x + fne(y*y)) in [1,12] /\
  fne(fne(x*x + fne(y*y)) + fne(z*z)) in [1,12] /\
  fne(fne(x*x + fne(y*y)) + z*z) in [1,12] /\
  fne(fne(u*u) + fne(v*v)) in [1b-64,3b64] /\
  fne(fne(fne(u*u) + fne(v*v)) + fne(w*w)) in [1b-64,3b64] /\
  fne(fne(fne(u*u) + fne(v*v)) + w*w) in [1b-64,3b64] /\
  fne(u*u + fne(v*v)) in [1b-64,3b64] /\
  fne(fne(u*u + fne(v*v)) + fne(w*w)) in [1b-64,3b64] /\
  fne(fne(u*u + fne(v*v)) + w*w) in [1b-64,3b64] /\
  dne(dne(x*x) + dne(y*y)) in [1,12] /\
  dne(dne(dne(x*x) + dne(y*y)) + dne(z*z)) in [1,12] /\
  dne(dne(dne(x*x) + dne(y*y)) + z*z) in [1,12] /\
  dne(x*x + dne(y*y)) in [1,12] /\
  dne(dne(x*x + dne(y*y)) + dne(z*z)) in [1,12] /\
  dne(dne(x*x + dne(y*y)) + z*z) in [1,12] /\
  dne(dne(h*h) + dne(k*k)) in [1b-512,3b512] /\
  dne(dne(dne(h*h) + dne(k*k)) + dne(t*t)) in [1b-512,3b512] /\
  dne(dne(dne(h*h) + dne(k*k)) + t*t) in [1b-512,3b512] /\
  dne(h*h + dne(k*k)) in [1b-512,3b512] /\
  dne(dne(h*h + dne(k*k)) + dne(t*t)) in [1b-512,3b512] /\
  dne(dne(h*h + dne(k*k)) + t*t) in [1b-512,3b512] /\
  fup(fup(x*x) + fup(y*y)) in [1,12] /\
  fup(fup(fup(x*x) + fup(y*y)) + fup(z*z)) in [1,12] /\
  fup(fup(fup(x*x) + fup(y*y)) + z*z) in [1,12] /\
  fup(x*x + fup(y*y)) in [1,12] /\
  fup(fup(x*x + fup(y*y)) + fup(z*z)) in [1,12] /\
  fup(fup(x*x + fup(y*y)) + z*z) in [1,12] /\
  fup(fup(u*u) + fup(v*v)) in [1b-64,3b64] /\
  fup(fup(fup(u*u) + fup(v*v)) + fup(w*w)) in [1b-64,3b64] /\
  fup(fup(fup(u*u) + fup(v*v)) + w*w) in [1b-64,3b64] /\
  fup(u*u + fup(v*v)) in [1b-64,3b64] /\
  fup(fup(u*u + fup(v*v)) + fup(w*w)) in [1b-64,3b64] /\
  fup(fup(u*u + fup(v*v)) + w*w) in [1b-64,3b64] /\
  dup(dup(x*x) + dup(y*y)) in [1,12] /\
  dup(dup(dup(x*x) + dup(y*y)) + dup(z*z)) in [1,12] /\
  dup(dup(dup(x*x) + dup(y*y)) + z*z) in [1,12] /\
  dup(x*x + dup(y*y)) in [1,12] /\
  dup(dup(x*x + dup(y*y)) + dup(z*z)) in [1,12] /\
  dup(dup(x*x + dup(y*y)) + z*z) in [1,12] /\
  dup(dup(h*h) + dup(k*k)) in [1b-512,3b512] /\
  dup(dup(dup(h*h) + dup(k*k)) + dup(t*t)) in [1b-512,3b512] /\
  dup(dup(dup(h*h) + dup(k*k)) + t*t) in [1b-512,3b512] /\
  dup(h*h + dup(k*k)) in [1b-512,3b512] /\
  dup(dup(h*h + dup(k*k)) + dup(t*t)) in [1b-512,3b512] /\
  dup(dup(h*h + dup(k*k)) + t*t) in [1b-512,3b512] /\
  fdn(fdn(x*x) + fdn(y*y)) in [1,12] /\
  fdn(fdn(fdn(x*x) + fdn(y*y)) + fdn(z*z)) in [1,12] /\
  fdn(fdn(fdn(x*x) + fdn(y*y)) + z*z) in [1,12] /\
  fdn(x*x + fdn(y*y)) in [1,12] /\
  fdn(fdn(x*x + fdn(y*y)) + fdn(z*z)) in [1,12] /\
  fdn(fdn(x*x + fdn(y*y)) + z*z) in [1,12] /\
  fdn(fdn(u*u) + fdn(v*v)) in [1b-64,3b64] /\
  fdn(fdn(fdn(u*u) + fdn(v*v)) + fdn(w*w)) in [1b-64,3b64] /\
  fdn(fdn(fdn(u*u) + fdn(v*v)) + w*w) in [1b-64,3b64] /\
  fdn(u*u + fdn(v*v)) in [1b-64,3b64] /\
  fdn(fdn(u*u + fdn(v*v)) + fdn(w*w)) in [1b-64,3b64] /\
  fdn(fdn(u*u + fdn(v*v)) + w*w) in [1b-64,3b64] /\
  ddn(ddn(x*x) + ddn(y*y)) in [1,12] /\
  ddn(ddn(ddn(x*x) + ddn(y*y)) + ddn(z*z)) in [1,12] /\
  ddn(ddn(ddn(x*x) + ddn(y*y)) + z*z) in [1,12] /\
  ddn(x*x + ddn(y*y)) in [1,12] /\
  ddn(ddn(x*x + ddn(y*y)) + ddn(z*z)) in [1,12] /\
  ddn(ddn(x*x + ddn(y*y)) + z*z) in [1,12] /\
  ddn(ddn(h*h) + ddn(k*k)) in [1b-512,3b512] /\
  ddn(ddn(ddn(h*h) + ddn(k*k)) + ddn(t*t)) in [1b-512,3b512] /\
  ddn(ddn(ddn(h*h) + ddn(k*k)) + t*t) in [1b-512,3b512] /\
  ddn(h*h + ddn(k*k)) in [1b-512,3b512] /\
  ddn(ddn(h*h + ddn(k*k)) + ddn(t*t)) in [1b-512,3b512] /\
  ddn(ddn(h*h + ddn(k*k)) + t*t) in [1b-512,3b512] /\
  fzr(fzr(x*x) + fzr(y*y)) in [1,12] /\
  fzr(fzr(fzr(x*x) + fzr(y*y)) + fzr(z*z)) in [1,12] /\
  fzr(fzr(fzr(x*x) + fzr(y*y)) + z*z) in [1,12] /\
  fzr(x*x + fzr(y*y)) in [1,12] /\
  fzr(fzr(x*x + fzr(y*y)) + fzr(z*z)) in [1,12] /\
  fzr(fzr(x*x + fzr(y*y)) + z*z) in [1,12] /\
  fzr(fzr(u*u) + fzr(v*v)) in [1b-64,3b64] /\
  fzr(fzr(fzr(u*u) + fzr(v*v)) + fzr(w*w)) in [1b-64,3b64] /\
  fzr(fzr(fzr(u*u) + fzr(v*v)) + w*w) in [1b-64,3b64] /\
  fzr(u*u + fzr(v*v)) in [1b-64,3b64] /\
  fzr(fzr(u*u + fzr(v*v)) + fzr(w*w)) in [1b-64,3b64] /\
  fzr(fzr(u*u + fzr(v*v)) + w*w) in [1b-64,3b64] /\
  dzr(dzr(x*x) + dzr(y*y)) in [1,12] /\
  dzr(dzr(dzr(x*x) + dzr(y*y)) + dzr(z*z)) in [1,12] /\
  dzr(dzr(dzr(x*x) + dzr(y*y)) + z*z) in [1,12] /\
  dzr(x*x + dzr(y*y)) in [1,12] /\
  dzr(dzr(x*x + dzr(y*y)) + dzr(z*z)) in [1,12] /\
  dzr(dzr(x*x + dzr(y*y)) + z*z) in [1,12] /\
  dzr(dzr(h*h) + dzr(k*k)) in [1b-512,3b512] /\
  dzr(dzr(dzr(h*h) + dzr(k*k)) + dzr(t*t)) in [1b-512,3b512] /\
  dzr(dzr(dzr(h*h) + dzr(k*k)) + t*t) in [1b-512,3b512] /\
  dzr(h*h + dzr(k*k)) in [1b-512,3b512] /\
  dzr(dzr(h*h + dzr(k*k)) + dzr(t*t)) in [1b-512,3b512] /\
  dzr(dzr(h*h + dzr(k*k)) + t*t) in [1b-512,3b512] }
