### march=native

before - 39200007.80983432 c/s
after - 45880671.40992167 c/s
after% speed: 1.17042506x

### jthreads, C-style IO desync

57130602.40963855 c/s
% speed to -march=native: 1.24519979x

### removed index, confusing global int array, using bitset now instead of uint64, and profiler function

64186400 c/s
% speed to jthreads: 1.12350294x
