#include "bitmap.h"
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Keep checks active even when the caller builds with NDEBUG. */
#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "line %d: %s failed\n", __LINE__, #expr); \
    exit(EXIT_FAILURE); \
} } while (0)

static size_t take_id(struct bitmap *pool, size_t start)
{
    size_t id = bm_find_next_zero(pool, start);
    if (id < pool->nbits)
        bm_set(pool, id);
    return id;
}

static void examples(void)
{
    unsigned long words[] = { ~0UL, 7UL };
    size_t n = BM_WORD_BITS + 1;
    struct bitmap pool, physical;
    CHECK(bm_bind(&pool, words, 2, n));
    CHECK(bm_bind(&physical, words, 2, 2 * BM_WORD_BITS));

    bool accepted = bm_bind(&pool, words, 1, n);
    CHECK(!accepted && pool.words == words && pool.nbits == n);
    printf("bind nbits=%zu supplied=1 required=%zu accepted=%d\n",
           n, bm_words(n), accepted);
    printf("tail words=[%#lx,%#lx] nbits=%zu\n", words[0], words[1], n);
    size_t raw = bm_find_next_zero(&physical, 0);
    size_t bounded = bm_find_next_zero(&pool, 0);
    CHECK(raw == BM_WORD_BITS + 3 && bounded == n);
    CHECK(bm_weight(&physical) == raw && bm_weight(&pool) == n);
    printf("next zero: physical=%zu bounded=%zu\n", raw, bounded);
    printf("weight:    physical=%zu bounded=%zu\n",
           bm_weight(&physical), bm_weight(&pool));

    words[0] = 0;
    words[1] = 8UL;
    size_t raw_set = bm_find_first_set(&physical);
    size_t logical_set = bm_find_first_set(&pool);
    CHECK(raw_set == BM_WORD_BITS + 3 && logical_set == n);
    CHECK(bm_set(&pool, BM_WORD_BITS));
    size_t first = bm_find_first_set(&pool);
    CHECK(first == BM_WORD_BITS);
    printf("first set: padding only physical=%zu bounded=%zu; after set(%zu)=%zu\n",
           raw_set, logical_set, BM_WORD_BITS, first);

    words[0] = ~0UL;
    CHECK(bm_clear(&pool, 2) && bm_clear(&pool, BM_WORD_BITS));
    size_t start = BM_WORD_BITS - 1;
    size_t from_base = bm_find_next_zero(&pool, start - start % BM_WORD_BITS);
    size_t from_bit = bm_find_next_zero(&pool, start);
    CHECK(from_base == 2 && from_bit == BM_WORD_BITS);
    printf("start=%zu word-aligned search=%zu bounded search=%zu\n",
           start, from_base, from_bit);

    size_t id = take_id(&pool, start);
    size_t hole = take_id(&pool, 0);
    size_t exhausted = take_id(&pool, 0);
    CHECK(id == from_bit && hole == 2 && exhausted == n);
    CHECK(bm_clear(&pool, id));
    size_t recycled = take_id(&pool, 0);
    CHECK(recycled == id);
    printf("claimed=%zu,%zu exhausted=%zu recycled=%zu\n",
           id, hole, exhausted, recycled);

    /* Prescribe the order of calls without introducing a C data race. */
    CHECK(bm_clear(&pool, hole));
    size_t a = bm_find_next_zero(&pool, 0);
    size_t suffix = bm_find_next_zero(&pool, id);
    CHECK(suffix == n && a == hole);
    printf("cursor=%zu suffix=%zu restart=%zu\n", id, suffix, a);
    size_t b = bm_find_next_zero(&pool, 0);
    bool set_a = bm_set(&pool, a);
    bool set_b = bm_set(&pool, b);
    CHECK(a == b && a == hole && set_a && set_b && bm_weight(&pool) == n);
    printf("split claim: A found=%zu B found=%zu A set=%d B set=%d\n",
           a, b, set_a, set_b);
}

static uint32_t state = UINT32_C(0x69ba7135);

static uint32_t draw(void)
{
    state = state * UINT32_C(1664525) + UINT32_C(1013904223);
    return state;
}

static size_t ref_find(const unsigned char *bits, size_t n, size_t start,
                       unsigned char value)
{
    for (size_t i = start; i < n; ++i)
        if (bits[i] == value)
            return i;
    return n;
}

static void compare(const struct bitmap *map, const unsigned char *bits)
{
    size_t n = map->nbits;
    size_t weight = 0;
    for (size_t i = 0; i < n; ++i) {
        weight += bits[i];
        CHECK(bm_test(map, i) == (bits[i] != 0));
    }
    CHECK(bm_weight(map) == weight);
    CHECK(bm_find_first_set(map) == ref_find(bits, n, 0, 1));
    for (size_t i = 0; i <= n + 1; ++i)
        CHECK(bm_find_next_zero(map, i) == ref_find(bits, n, i, 0));
    CHECK(bm_find_next_zero(map, SIZE_MAX) == n);
}

static void oracle(void)
{
    enum { CAP = 3 };
    unsigned char bits[CAP * BM_WORD_BITS];
    unsigned long words[CAP];
    size_t states = 0;
    uint32_t seed = state;
    struct bitmap map;
    CHECK(bm_bind(&map, NULL, 0, 0));
    compare(&map, NULL);
    CHECK(!bm_set(&map, 0) && !bm_clear(&map, 0) && !bm_test(&map, 0));
    CHECK(!bm_bind(&map, NULL, 1, 1));
    CHECK(bm_words(SIZE_MAX) == (SIZE_MAX - 1) / BM_WORD_BITS + 1);

    for (size_t n = 0; n <= 2 * BM_WORD_BITS + 1; ++n) {
        CHECK(bm_bind(&map, words, CAP, n));
        for (unsigned pattern = 0; pattern < 32; ++pattern) {
            /* Pack the reference bytes from high to low, including padding. */
            for (size_t w = 0; w < CAP; ++w) {
                words[w] = 0;
                for (size_t j = BM_WORD_BITS; j-- > 0;) {
                    size_t i = w * BM_WORD_BITS + j;
                    unsigned char bit = (unsigned char)(draw() >> 31);
                    if (i < n && pattern < 2)
                        bit = (unsigned char)pattern;
                    bits[i] = bit;
                    words[w] = (words[w] << 1) | bit;
                }
            }

            unsigned long original[CAP];
            memcpy(original, words, sizeof words);
            CHECK(!bm_set(&map, n) && !bm_clear(&map, n));
            CHECK(!bm_set(&map, SIZE_MAX) && !bm_clear(&map, SIZE_MAX));
            CHECK(!bm_test(&map, n) && !bm_test(&map, SIZE_MAX));
            CHECK(memcmp(original, words, sizeof words) == 0);
            compare(&map, bits);
            ++states;
            for (unsigned step = 0; n && step < 4; ++step) {
                size_t bit = draw() % n;
                if (step % 2 == 0) {
                    CHECK(bm_set(&map, bit));
                    bits[bit] = 1;
                } else {
                    CHECK(bm_clear(&map, bit));
                    bits[bit] = 0;
                }
                compare(&map, bits);
                ++states;
            }
        }
    }
    printf("oracle: seed=%08" PRIx32 " word_bits=%zu sizes=0..%zu states=%zu OK\n",
           seed, BM_WORD_BITS, 2 * BM_WORD_BITS + 1, states);
}

/* A monotonic fill isolates the cost of revisiting already full words. */
static void fill(bool use_cursor)
{
    enum { IDS = 4096 };
    unsigned long words[(IDS + BM_WORD_BITS - 1) / BM_WORD_BITS] = {0};
    struct bitmap pool;
    CHECK(bm_bind(&pool, words, sizeof words / sizeof *words, IDS));
    size_t start = 0;
    for (size_t i = 0; i < IDS; ++i) {
        size_t id = take_id(&pool, start);
        CHECK(id == i);
        if (use_cursor)
            start = id + 1;
    }
    CHECK(bm_weight(&pool) == IDS);
    printf("fill %s: %zu IDs\n", use_cursor ? "cursor" : "restart", pool.nbits);
}

int main(int argc, char **argv)
{
    if (argc == 1) {
        oracle();
        examples();
        return EXIT_SUCCESS;
    }
    if (argc == 2 && strcmp(argv[1], "restart") == 0)
        fill(false);
    else if (argc == 2 && strcmp(argv[1], "cursor") == 0)
        fill(true);
    else {
        fputs("usage: bitmap-check [restart|cursor]\n", stderr);
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
