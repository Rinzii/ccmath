# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
{ u in [0,192] /\ @FIX(j,0) /\ x-u in [-1b-45,1b-45] /\ d-(x-j) in [-1b-45,1b-45] /\ d in [-0.5,0.5] ->
  j-u in [-0x1.00000000004p-1,0x1.00000000004p-1] /\ j in [0,192] }
j-u -> (x-u)+(d-(x-j))-d;
