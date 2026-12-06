# Copyright (c) Ian Pike
# Copyright (c) CCMath contributors
#
# CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
# See LICENSE for more information.
#
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

# FIX includes subnormals on the binary64 grid. Gappa's unbounded exponent range requires a separate finite bound on d.
d = 2*x;
{ @FLT(x,53) /\ @FIX(x,-1074) /\ x in [-1024,1024] ->
  d in [-2048,2048] /\ float<ieee_64,ne>(d) - d in [0,0] /\
  float<ieee_64,up>(d) - d in [0,0] /\ float<ieee_64,dn>(d) - d in [0,0] /\
  float<ieee_64,zr>(d) - d in [0,0] }
