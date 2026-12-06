# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
# y denotes the source y6, L = log2(base), and k is the signed shift of the high word.
{ y in [-1b69,1b69] /\ m+l-y*(ah+al) in [-1b-80,1b-80] /\
  x-(m+k) in [-1b-35,1b-35] /\ d-(x-hm) in [-1b-52,1b-52] /\ v-(d+l) in [-1b-79,1b-79] ->
  (hm+v-k)-y*L-y*((ah+al)-L) in [-1b-34,1b-34] }
(hm+v-k)-y*L-y*((ah+al)-L) -> (v-(d+l))+(d-(x-hm))+(x-(m+k))+(m+l-y*(ah+al));
