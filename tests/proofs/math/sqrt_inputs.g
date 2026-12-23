# Copyright (c) CCMath contributors
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

# r is the reduced magnitude in atan and a is the large argument magnitude in acos_kernel.
@r32ne = float<ieee_32,ne>;
@r32up = float<ieee_32,up>;
@r32dn = float<ieee_32,dn>;
@r32zr = float<ieee_32,zr>;
@r64ne = float<ieee_64,ne>;
@r64up = float<ieee_64,up>;
@r64dn = float<ieee_64,dn>;
@r64zr = float<ieee_64,zr>;

{ r in [0, 1] /\ a in [0.5, 1] ->
  r32ne(1 + r32ne(r32ne(r) * r32ne(r))) in [1, 2] /\
  r32ne(0.5 + r32ne(-0.5 * a)) in [0, 0.25] /\
  r32ne(0.5 - 0.5 * a) in [0, 0.25] /\
  r32up(1 + r32up(r32up(r) * r32up(r))) in [1, 2] /\
  r32up(0.5 + r32up(-0.5 * a)) in [0, 0.25] /\
  r32up(0.5 - 0.5 * a) in [0, 0.25] /\
  r32dn(1 + r32dn(r32dn(r) * r32dn(r))) in [1, 2] /\
  r32dn(0.5 + r32dn(-0.5 * a)) in [0, 0.25] /\
  r32dn(0.5 - 0.5 * a) in [0, 0.25] /\
  r32zr(1 + r32zr(r32zr(r) * r32zr(r))) in [1, 2] /\
  r32zr(0.5 + r32zr(-0.5 * a)) in [0, 0.25] /\
  r32zr(0.5 - 0.5 * a) in [0, 0.25] /\
  r64ne(1 + r64ne(r64ne(r) * r64ne(r))) in [1, 2] /\
  r64ne(0.5 + r64ne(-0.5 * a)) in [0, 0.25] /\
  r64ne(0.5 - 0.5 * a) in [0, 0.25] /\
  r64up(1 + r64up(r64up(r) * r64up(r))) in [1, 2] /\
  r64up(0.5 + r64up(-0.5 * a)) in [0, 0.25] /\
  r64up(0.5 - 0.5 * a) in [0, 0.25] /\
  r64dn(1 + r64dn(r64dn(r) * r64dn(r))) in [1, 2] /\
  r64dn(0.5 + r64dn(-0.5 * a)) in [0, 0.25] /\
  r64dn(0.5 - 0.5 * a) in [0, 0.25] /\
  r64zr(1 + r64zr(r64zr(r) * r64zr(r))) in [1, 2] /\
  r64zr(0.5 + r64zr(-0.5 * a)) in [0, 0.25] /\
  r64zr(0.5 - 0.5 * a) in [0, 0.25] }
