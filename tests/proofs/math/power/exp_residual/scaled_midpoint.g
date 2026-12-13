@rnd = float<ieee_64,ne>;
fast = rnd(v);
scaled = rnd(fast*1b-512);
back = rnd(scaled*1b512);
gap = rnd(fast-back);
{ |fast| in [1b-580,2] ->
  scaled-fast*1b-512 in [-1b-1075,1b-1075] /\
  back-scaled*1b512 in [0,0] /\
  gap-(fast-scaled*1b512) in [0,0] /\
  gap in [-1b-563,1b-563] }
fast-back -> -((back-scaled*1b512) + (scaled-fast*1b-512)*1b512);
$ |fast| in (1b-562,1b-561,1b-510);
