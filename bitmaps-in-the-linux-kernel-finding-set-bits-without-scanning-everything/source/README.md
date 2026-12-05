# Bounded ID bitmap

Run `make check` in this directory with a C11 compiler and make. The program checks the word operations against a byte-per-ID model, then exercises short storage, dirty padding, offsets, exhaustion, reuse and a split claim. Every case is local and deterministic. `make clean` removes the program. To exercise the plain C bit-count loops on GCC or Clang, run `make clean` followed by `make CPPFLAGS=-DBM_PORTABLE check`.

Include [bitmap.h](bitmap.h) and compile [bitmap.c](bitmap.c) with your application. The caller supplies initialized unsigned longs, their actual count, a writable struct bitmap and a logical length to bm_bind. Use zero-initialized words for a fresh ID pool. Check the bind result before using the view. Passing NULL storage is valid for an empty map. Storage must outlive every view. The implementation assumes unsigned long has no padding bits, as on Linux.

bm_set and bm_clear return true for any valid index, including an idempotent update. bm_test returns false outside the logical range. Searches return the logical length on a miss. A zero search includes its starting bit and stops at the end. bm_weight counts only logical bits. Single-threaded callers can use take_id in [check.c](check.c) as a minimal allocator. Shared access requires synchronization covering both selection and reservation, and release under the same protocol.

## Counting word visits

The restart and cursor modes of bitmap-check each claim an initially empty pool in order. To count executions of the search loop's word load with GCC coverage, run the following in a fresh copy of this directory. Repeat in a second fresh copy, replacing restart with cursor. Separate copies keep the counters independent.

```sh
gcc -std=c11 -Wall -Wextra -Werror -O0 --coverage -c bitmap.c
gcc -std=c11 -Wall -Wextra -Werror -O0 --coverage bitmap.o check.c -o bitmap-check
./bitmap-check restart
gcov bitmap.c
awk '/static size_t find_from/,/size_t bm_find_first_set/' bitmap.c.gcov | grep 'unsigned long word = map->words'
```

The count in the left column belongs to find_from. The final weight check has its own loop elsewhere in the file.
