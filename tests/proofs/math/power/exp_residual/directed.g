# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
# The directed correction compares a *rounded* difference. Its high-word residual
# lies in the half interval, but the real difference need not lie in it.
@up = float<ieee_64,up>;
x = 0x1.fffffffffffffp-2;
r = up(up(x+1b52)-1b52); d = up(x-r);
{ r in [1,1] /\ d in [-0.5,-0.5] /\ x-r in [-0x1.00000000000008p-1,-0x1.00000000000008p-1] }
