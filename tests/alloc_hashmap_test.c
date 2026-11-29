#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "minunit.h"
#include "../src/hashmap.h"
#include "alloc_fail.h"

/* Allocation-failure tests for hashmap; built and run by `make test-alloc` */

#define NUM_KEYS 24

static void key_name(int i, char* buf, size_t size) {
    snprintf(buf, size, "key-%d", i);
}

/* hashmap_init_alt returns HASHMAP_FAILURE, or a usable hashmap */
static int op_init(void* p) {
    (void)p;
    HashMap t;
    if (hashmap_init_alt(&t, 4, NULL) != HASHMAP_SUCCESS)
        return 0;
    int* v = hashmap_set_int(&t, "x", 1);
    int bad = v != NULL && *(int*)hashmap_get(&t, "x") != 1;
    hashmap_destroy(&t);
    return bad;
}

typedef struct {
    HashMap h;
    int ok;
} hm_ctx;

static void setup_small(void* p) {
    hm_ctx* c = (hm_ctx*)p;
    c->ok = hashmap_init_alt(&c->h, 2, NULL) == HASHMAP_SUCCESS;  /* small: adding forces growth */
}

static void teardown(void* p) {
    hm_ctx* c = (hm_ctx*)p;
    if (c->ok)
        hashmap_destroy(&c->h);
}

/*  each typed set returns the stored copy, or NULL leaving the map as it was
    (the copy is freed: LeakSanitizer would catch a leak) */
static int op_set_many(void* p) {
    hm_ctx* c = (hm_ctx*)p;
    if (!c->ok)
        return 0;
    char present[NUM_KEYS] = {0};
    uint64_t count = 0;
    int i, bad = 0;
    char key[32];
    for (i = 0; i < NUM_KEYS; ++i) {
        key_name(i, key, sizeof(key));
        void* v;
        switch (i % 4) {
            case 0: v = hashmap_set_int(&c->h, key, i); break;
            case 1: v = hashmap_set_double(&c->h, key, i + 0.5); break;
            case 2: v = hashmap_set_long(&c->h, key, (long)i * 1000); break;
            default: v = hashmap_set_string(&c->h, key, key); break;
        }
        if (v != NULL) {
            present[i] = 1;
            ++count;
        }
        bad |= c->h.used_nodes != count;
    }
    for (i = 0; i < NUM_KEYS; ++i) {
        key_name(i, key, sizeof(key));
        void* v = hashmap_get(&c->h, key);
        if (!present[i]) {
            bad |= v != NULL;
            continue;
        }
        switch (i % 4) {
            case 0: bad |= v == NULL || *(int*)v != i; break;
            case 1: bad |= v == NULL || *(double*)v != i + 0.5; break;
            case 2: bad |= v == NULL || *(long*)v != (long)i * 1000; break;
            default: bad |= v == NULL || strcmp((char*)v, key) != 0; break;
        }
    }
    return bad;
}

static void setup_filled(void* p) {
    hm_ctx* c = (hm_ctx*)p;
    setup_small(p);
    if (!c->ok)
        return;
    char key[32];
    int i;
    for (i = 0; i < 5; ++i) {
        key_name(i, key, sizeof(key));
        hashmap_set_int(&c->h, key, i);
    }
}

/* overwriting a key either stores the new value or leaves the old one */
static int op_overwrite(void* p) {
    hm_ctx* c = (hm_ctx*)p;
    if (!c->ok)
        return 0;
    int* v = hashmap_set_int(&c->h, "key-2", 200);
    int* now = (int*)hashmap_get(&c->h, "key-2");
    if (v == NULL)
        return now == NULL || *now != 2;
    return now != v || *now != 200 || c->h.used_nodes != 5;
}

/* hashmap_keys returns NULL, or every key */
static int op_keys(void* p) {
    hm_ctx* c = (hm_ctx*)p;
    if (!c->ok)
        return 0;
    char** keys = hashmap_keys(&c->h);
    if (keys == NULL)
        return 0;
    int bad = 0;
    uint64_t i;
    for (i = 0; i < c->h.used_nodes; ++i) {
        bad |= keys[i] == NULL || hashmap_get(&c->h, keys[i]) == NULL;
        free(keys[i]);
    }
    free(keys);
    return bad;
}


MU_TEST(test_init) {
    mu_assert_alloc_sweep(NULL, op_init, NULL, NULL);
}

MU_TEST(test_set_many) {
    hm_ctx c;
    mu_assert_alloc_sweep(setup_small, op_set_many, teardown, &c);
}

MU_TEST(test_overwrite) {
    hm_ctx c;
    mu_assert_alloc_sweep(setup_filled, op_overwrite, teardown, &c);
}

MU_TEST(test_keys) {
    hm_ctx c;
    mu_assert_alloc_sweep(setup_filled, op_keys, teardown, &c);
}


MU_TEST_SUITE(test_suite) {
    MU_RUN_TEST(test_init);
    MU_RUN_TEST(test_set_many);
    MU_RUN_TEST(test_overwrite);
    MU_RUN_TEST(test_keys);
}

int main(void) {
    printf("\nRunning hashmap allocation-failure tests...\n");
    MU_RUN_SUITE(test_suite);
    MU_REPORT();
    printf("Number failed tests: %d\n", minunit_fail);
    return minunit_fail;
}
