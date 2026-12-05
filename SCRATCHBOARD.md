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

### added test mode and other template stuff, also relaxed ordering on some drawing loads

before relaxed: 54704595.185996 c/s
after relaxed: 54318305.268876 c/s

Barely 0 difference, for some reason program is slower than b4 more standardized benchmarks; will write off for now and focus on cleaning up the code

### removed total_local_drawings variable

63918676.733781 c/s

essentially same as when using bitset and the anomaly of the lower speed is found
