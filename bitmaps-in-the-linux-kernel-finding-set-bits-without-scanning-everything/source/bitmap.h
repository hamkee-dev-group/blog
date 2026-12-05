#ifndef HAMKEE_BITMAP_H
#define HAMKEE_BITMAP_H

#include <limits.h>
#include <stdbool.h>
#include <stddef.h>

/* Linux-style targets have no padding bits in unsigned long. */
#define BM_WORD_BITS (sizeof(unsigned long) * CHAR_BIT)

struct bitmap {
    unsigned long *words;
    size_t nbits;
};

/* Bind initialized caller-owned words. A rejected bind leaves *map alone. */
size_t bm_words(size_t nbits);
bool bm_bind(struct bitmap *map, unsigned long *words, size_t capacity,
             size_t nbits);

/* Invalid indices return false. Set and clear report index validity. */
bool bm_set(struct bitmap *map, size_t bit);
bool bm_clear(struct bitmap *map, size_t bit);
bool bm_test(const struct bitmap *map, size_t bit);

/* Searches return nbits on a miss. Start is inclusive, with no wrap. */
size_t bm_find_first_set(const struct bitmap *map);
size_t bm_find_next_zero(const struct bitmap *map, size_t start);
size_t bm_weight(const struct bitmap *map);

#endif
