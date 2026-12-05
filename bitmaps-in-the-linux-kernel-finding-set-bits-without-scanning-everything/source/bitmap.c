#include "bitmap.h"

/* Check the word-width assumption used by the masks. */
_Static_assert((ULONG_MAX >> (BM_WORD_BITS - 1)) == 1UL,
               "unsigned long must have no padding bits");

size_t bm_words(size_t nbits)
{
    return nbits / BM_WORD_BITS + (nbits % BM_WORD_BITS != 0);
}

bool bm_bind(struct bitmap *map, unsigned long *words, size_t capacity,
             size_t nbits)
{
    if (bm_words(nbits) > capacity || (nbits && !words))
        return false;
    *map = (struct bitmap){ .words = words, .nbits = nbits };
    return true;
}

static unsigned long bit_mask(size_t bit)
{
    return 1UL << (bit % BM_WORD_BITS);
}

bool bm_set(struct bitmap *map, size_t bit)
{
    if (bit >= map->nbits)
        return false;
    map->words[bit / BM_WORD_BITS] |= bit_mask(bit);
    return true;
}

bool bm_clear(struct bitmap *map, size_t bit)
{
    if (bit >= map->nbits)
        return false;
    map->words[bit / BM_WORD_BITS] &= ~bit_mask(bit);
    return true;
}

bool bm_test(const struct bitmap *map, size_t bit)
{
    return bit < map->nbits && (map->words[bit / BM_WORD_BITS] & bit_mask(bit));
}

static unsigned long last_mask(size_t nbits)
{
    size_t used = nbits % BM_WORD_BITS;
    return used ? (1UL << used) - 1UL : ~0UL;
}

/* Called only for a nonzero candidate word. */
static size_t low_bit(unsigned long word)
{
#if (defined(__GNUC__) || defined(__clang__)) && !defined(BM_PORTABLE)
    return (size_t)__builtin_ctzl(word);
#else
    size_t offset = 0;
    while ((word & 1UL) == 0) {
        ++offset;
        word >>= 1;
    }
    return offset;
#endif
}

static size_t find_from(const struct bitmap *map, size_t start, bool want_zero)
{
    if (start >= map->nbits)
        return map->nbits;

    size_t count = bm_words(map->nbits);
    unsigned long allowed = ~0UL << (start % BM_WORD_BITS);
    for (size_t i = start / BM_WORD_BITS; i < count; ++i) {
        unsigned long word = map->words[i];
        unsigned long candidates = want_zero ? ~word : word;
        if (i == count - 1)
            allowed &= last_mask(map->nbits);
        candidates &= allowed;
        if (candidates)
            return i * BM_WORD_BITS + low_bit(candidates);
        allowed = ~0UL;
    }
    return map->nbits;
}

size_t bm_find_first_set(const struct bitmap *map)
{
    return find_from(map, 0, false);
}

size_t bm_find_next_zero(const struct bitmap *map, size_t start)
{
    return find_from(map, start, true);
}

size_t bm_weight(const struct bitmap *map)
{
    size_t weight = 0;
    size_t count = bm_words(map->nbits);
    for (size_t i = 0; i < count; ++i) {
        unsigned long word = map->words[i];
        if (i == count - 1)
            word &= last_mask(map->nbits);
#if (defined(__GNUC__) || defined(__clang__)) && !defined(BM_PORTABLE)
        weight += (size_t)__builtin_popcountl(word);
#else
        while (word) {
            word &= word - 1UL;
            ++weight;
        }
#endif
    }
    return weight;
}
