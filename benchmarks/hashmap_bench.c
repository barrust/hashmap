#include "bench.h"
#include "../src/hashmap.h"

#define NUM_KEYS  1000000
#define LONG_KEYS 300000

static char** make_keys(int n, const char* prefix, int width) {
    char** keys = (char**)malloc(n * sizeof(char*));
    int i;
    for (i = 0; i < n; ++i) {
        keys[i] = (char*)malloc(width + 32);
        /* pad to `width` characters so key length can be varied */
        snprintf(keys[i], width + 32, "%s-%0*llu", prefix, width, (unsigned long long)bench_rand());
    }
    return keys;
}

static void free_keys(char** keys, int n) {
    int i;
    for (i = 0; i < n; ++i)
        free(keys[i]);
    free(keys);
}

int main(void) {
    printf("hashmap\n");
    char** keys = make_keys(NUM_KEYS, "key", 8);
    char** missing = make_keys(NUM_KEYS, "missing", 8);
    int i;
    static int value = 42;

    HashMap h;
    hashmap_init(&h);
    BENCH("hashmap_set_int (from 1024 slots)", NUM_KEYS,
          for (i = 0; i < NUM_KEYS; ++i) bench_sink += (hashmap_set_int(&h, keys[i], i) != NULL));
    BENCH("hashmap_get (present)", NUM_KEYS,
          for (i = 0; i < NUM_KEYS; ++i) bench_sink += (hashmap_get(&h, keys[i]) != NULL));
    BENCH("hashmap_get (missing)", NUM_KEYS,
          for (i = 0; i < NUM_KEYS; ++i) bench_sink += (hashmap_get(&h, missing[i]) != NULL));
    BENCH("hashmap_set_int (overwrite)", NUM_KEYS,
          for (i = 0; i < NUM_KEYS; ++i) bench_sink += (hashmap_set_int(&h, keys[i], -i) != NULL));

    char** ks;
    BENCH("hashmap_keys", NUM_KEYS, ks = hashmap_keys(&h));
    for (i = 0; i < (int)h.used_nodes; ++i)
        free(ks[i]);
    free(ks);

    BENCH("hashmap_remove (half)", NUM_KEYS / 2,
          for (i = 0; i < NUM_KEYS; i += 2) bench_sink += (hashmap_remove(&h, keys[i]) != NULL));
    uint64_t remaining = h.used_nodes;
    BENCH("hashmap_destroy", remaining, hashmap_destroy(&h));

    /* caller-owned values: no per-value allocation */
    hashmap_init(&h);
    BENCH("hashmap_set (caller pointer)", NUM_KEYS,
          for (i = 0; i < NUM_KEYS; ++i) bench_sink += (hashmap_set(&h, keys[i], &value) != NULL));
    hashmap_destroy(&h);

    /* growth from a tiny table isolates resizing */
    hashmap_init_alt(&h, 4, NULL);
    BENCH("hashmap_set (from 4 slots)", NUM_KEYS,
          for (i = 0; i < NUM_KEYS; ++i) bench_sink += (hashmap_set(&h, keys[i], &value) != NULL));
    hashmap_destroy(&h);

    /* long keys: lookups that compare / measure keys pay for their length */
    char** long_keys = make_keys(LONG_KEYS, "a-much-longer-key-prefix", 48);
    hashmap_init(&h);
    for (i = 0; i < LONG_KEYS; ++i)
        hashmap_set(&h, long_keys[i], &value);
    BENCH("hashmap_get (present, ~72-char keys)", LONG_KEYS,
          for (i = 0; i < LONG_KEYS; ++i) bench_sink += (hashmap_get(&h, long_keys[i]) != NULL));
    hashmap_destroy(&h);
    free_keys(long_keys, LONG_KEYS);

    free_keys(keys, NUM_KEYS);
    free_keys(missing, NUM_KEYS);
    return 0;
}
