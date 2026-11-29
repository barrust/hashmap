#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

#include "minunit.h"
#include "../src/hashmap.h"


/* every key hashes to 7: on an 8-slot table, collisions wrap around the end */
static uint64_t hash_seven(const char *key) {
    (void)key;
    return 7;
}

/*  a deliberately poor hash: only 5 values, all just below 2^64, so for any
    power-of-two table size they land in the last slots and the long probe
    runs wrap around the end of the table */
static uint64_t hash_poor(const char *key) {
    size_t len = strlen(key);
    return UINT64_MAX - (len ? (unsigned char)key[len - 1] % 5 : 0);
}

// the basic set to use!
HashMap h;


void test_setup(void) {
    hashmap_init(&h);
}

void test_teardown(void) {
    hashmap_destroy(&h);
}


/*******************************************************************************
*   Test the setup
*******************************************************************************/
MU_TEST(test_default_setup) {
    mu_assert_int_eq(1024, h.number_nodes);  /* 1024 is the INITIAL_NUM_ELEMENTS definition! */
    mu_assert_int_eq(0, h.used_nodes);
}

MU_TEST(test_non_default_setup) {
    HashMap q;
    hashmap_init_alt(&q, 500, NULL); // for now, ignore the hash function
    mu_assert_int_eq(500, q.number_nodes);
    mu_assert_int_eq(0, q.used_nodes);
    hashmap_destroy(&q);
}

/*******************************************************************************
*   Test Utility Setters
*******************************************************************************/
MU_TEST(test_hashmap_set_int) {
    int* t = hashmap_set_int(&h, "100", 100);
    mu_assert_int_eq(100, *t);
    mu_assert_int_eq(1, hashmap_number_keys(h));
}

MU_TEST(test_hashmap_set_long) {
    long* t = hashmap_set_long(&h, "100", 100);
    mu_assert_int_eq(100, *t);
    mu_assert_int_eq(1, hashmap_number_keys(h));
}

MU_TEST(test_hashmap_set_float) {
    float v = 0.111;
    float* t = hashmap_set_float(&h, "100", v);
    mu_assert_double_eq(v, *t);
    mu_assert_int_eq(1, hashmap_number_keys(h));
}

MU_TEST(test_hashmap_set_double) {
    double v = 0.1110000833869;
    double* t = hashmap_set_double(&h, "100", v);
    mu_assert_double_eq(v, *t);
    mu_assert_int_eq(1, hashmap_number_keys(h));
}

MU_TEST(test_hashmap_set_string) {
    char* t = hashmap_set_string(&h, "key", (char*)"another value");
    mu_assert_string_eq(t, "another value");
    mu_assert_int_eq(1, hashmap_number_keys(h));
}


/*******************************************************************************
*   Test Setters
*******************************************************************************/
MU_TEST(test_hashmap_set) {
    // hashmap_set does not auto remove the item from the stack (free)
    char v[] = "this is a test";
    void* t = hashmap_set(&h, "test", v);
    mu_assert_string_eq(v, (char*)t);

    char q[] = "THIS IS STILL A TEST";
    t = hashmap_set(&h, "test", q);
    mu_assert_string_eq(v, (char*)t);  // it gives you the old value back!
}

MU_TEST(test_hashmap_set_alt) {
    // hashmap_set_alt auto tries to free memory when it is cleaned up!
    char* v = (char*)calloc(25, sizeof(char));
    snprintf(v, 25, "this is a test");
    void* t = hashmap_set_alt(&h, "test", v);
    mu_assert_string_eq(v, (char*)t);

    char* q = (char*)calloc(25, sizeof(char));
    snprintf(q, 25, "THIS IS STILL A TEST");
    t = hashmap_set_alt(&h, "test", q);
    mu_assert_string_eq(q, (char*)t);  // it gives you the old value back!
}


/*******************************************************************************
*   Test Getters
*******************************************************************************/
MU_TEST(test_hashmap_get) {
    for (int i = 0; i < 3000; ++i) {
        char key[15] = {0};
        char* val = (char*)calloc(15, sizeof(char));
        snprintf(key, sizeof(key), "%d", i);
        snprintf(val, 15, "%d-v", i);
        hashmap_set(&h, key, val);
    }

    /* now test things out! */
    int errors = 0;
    for (int i = 0; i < 3000; ++i) {
        char key[15] = {0};
        char tmp[15] = {0};
        snprintf(key, sizeof(key), "%d", i);
        snprintf(tmp, sizeof(tmp), "%d-v", i);
        void* val = hashmap_get(&h, key);
        errors += (strcmp(tmp, (char*)val) == 0) ? 0 : 1;
        free(val); // cleanup
    }
    mu_assert_int_eq(0, errors);
}

MU_TEST(test_hashmap_get_changed) {
    for (int i = 0; i < 3000; ++i) {
        char key[15] = {0};
        char* val = (char*)calloc(15, sizeof(char));
        snprintf(key, sizeof(key), "%d", i);
        snprintf(val, 15, "%d-v", i);
        hashmap_set(&h, key, val);
    }

    for (int i = 0; i < 3000; ++i) {
        char key[15] = {0};
        char* val = (char*)calloc(15, sizeof(char));
        snprintf(key, sizeof(key), "%d", i);
        snprintf(val, 15, "%d-v", i + 100);
        void* old = hashmap_set(&h, key, val);
        free(old);
    }

    /* now test things out! */
    int errors = 0;
    for (int i = 0; i < 3000; ++i) {
        char key[15] = {0};
        char tmp[15] = {0};
        snprintf(key, sizeof(key), "%d", i);
        snprintf(tmp, sizeof(tmp), "%d-v", i + 100);  // this should be what we pull out
        void* val = hashmap_get(&h, key);
        errors += (strcmp(tmp, (char*)val) == 0) ? 0 : 1;
        free(val); // cleanup
    }
    mu_assert_int_eq(0, errors);
}

MU_TEST(test_hashmap_get_not_found) {

    for (int i = 0; i < 3000; ++i) {
        char key[15] = {0};
        char val[15] = {0};
        snprintf(key, sizeof(key), "%d", i);
        snprintf(val, 15, "%d-v", i);
        hashmap_set(&h, key, val);
    }

    mu_assert_null(hashmap_get(&h, "a"));
    mu_assert_null(hashmap_get(&h, "3001"));
    mu_assert_not_null(hashmap_get(&h, "2999"));
}

/*******************************************************************************
*   Test Removal
*******************************************************************************/
MU_TEST(test_hashmap_remove) {
    for (int i = 0; i < 3000; ++i) {
        char key[15] = {0};
        char* val = (char*)calloc(15, sizeof(char));
        snprintf(key, sizeof(key), "%d", i);
        snprintf(val, 15, "%d-v", i);
        hashmap_set(&h, key, val);
    }

    // test getting back what we expected
    int errors = 0;
    for (int i = 0; i < 3000; i+=2) {
        char key[15] = {0};
        char val[15] = {0};
        snprintf(key, sizeof(key), "%d", i);
        snprintf(val, 15, "%d-v", i);
        void* v = hashmap_remove(&h, key);
        errors += (strcmp(val, (char*)v) == 0) ? 0 : 1;
        free(v); // cleanup
    }
    mu_assert_int_eq(0, errors);

    // test not present what was removed
    errors = 0;
    for (int i = 0; i < 3000; i+=2) {
        char key[15] = {0};
        snprintf(key, sizeof(key), "%d", i);
        void* v = hashmap_remove(&h, key);
        errors += (v == NULL) ? 0 : 1;
    }
    mu_assert_int_eq(0, errors);

    // test present what was left
    errors = 0;
    for (int i = 1; i < 3000; i+=2) {
        char key[15] = {0};
        char val[15] = {0};
        snprintf(key, sizeof(key), "%d", i);
        snprintf(val, 15, "%d-v", i);
        void* v = hashmap_get(&h, key);
        errors += (v != NULL && strcmp((char*)v, val) == 0) ? 0 : 1;
        free(v); // cleanup
    }
    mu_assert_int_eq(0, errors);
}

MU_TEST(test_hashmap_remove_mallocd) {
    for (int i = 0; i < 3000; ++i) {
        char key[15] = {0};
        char* val = (char*)calloc(15, sizeof(char));
        snprintf(key, sizeof(key), "%d", i);
        snprintf(val, 15, "%d-v", i);
        hashmap_set_alt(&h, key, val);
    }

    // test getting back NULL since it will try to free it for us
    int errors = 0;
    for (int i = 0; i < 3000; i+=2) {
        char key[15] = {0};
        char val[15] = {0};
        snprintf(key, sizeof(key), "%d", i);
        snprintf(val, 15, "%d-v", i);
        void* v = hashmap_remove(&h, key);
        errors += (v == NULL) ? 0 : 1;
    }
    mu_assert_int_eq(0, errors);

    // test not present what was removed
    errors = 0;
    for (int i = 0; i < 3000; i+=2) {
        char key[15] = {0};
        snprintf(key, sizeof(key), "%d", i);
        void* v = hashmap_remove(&h, key);
        errors += (v == NULL) ? 0 : 1;
    }
    mu_assert_int_eq(0, errors);

    // test present what was left
    errors = 0;
    for (int i = 1; i < 3000; i+=2) {
        char key[15] = {0};
        char val[15] = {0};
        snprintf(key, sizeof(key), "%d", i);
        snprintf(val, 15, "%d-v", i);
        void* v = hashmap_get(&h, key);
        errors += (v != NULL && strcmp((char*)v, val) == 0) ? 0 : 1;
    }
    mu_assert_int_eq(0, errors);
}

/*******************************************************************************
*   Test Keys
*******************************************************************************/
MU_TEST(test_hashmap_keys) {
    // add some values
    for (int i = 0; i < 3000; ++i) {
        char key[15] = {0};
        char* val = (char*)calloc(15, sizeof(char));
        snprintf(key, sizeof(key), "%d", i);
        snprintf(val, 15, "%d-v", i);
        hashmap_set(&h, key, val);
    }

    char** keys = hashmap_keys(&h);
    // make some tests
    int errors = 0;
    unsigned s = hashmap_number_keys(h);
    for (unsigned int i = 0; i < s; ++i) {
        void* val = hashmap_get(&h, keys[i]);
        int key_i = atoi(keys[i]);
        char val_c[15] = {0};
        snprintf(val_c, sizeof(val_c), "%d-v", key_i);
        errors += (val != NULL && strcmp((char*)val, val_c) == 0) ? 0 : 1;
        free(val);
    }
    mu_assert_int_eq(0, errors);

    // free the data
    for (unsigned int i = 0; i < hashmap_number_keys(h); ++i) {
        free(keys[i]);
    }
    free(keys);

}

/*******************************************************************************
*   Test Statistics
*******************************************************************************/
MU_TEST(test_hashmap_stat) {
    for (int i = 0; i < 55000; ++i) {
        char key[15] = {0};
        char val[15] = {0};
        snprintf(key, sizeof(key), "%d", i);
        snprintf(val, 15, "%d-v", i);
        hashmap_set(&h, key, val);
    }

    /* save the printout to a buffer */
    int stdout_save;
    char buffer[2046] = {0};
    fflush(stdout); //clean everything first
    stdout_save = dup(STDOUT_FILENO); //save the stdout state
    freopen("output_file", "a", stdout); //redirect stdout to null pointer
    setvbuf(stdout, buffer, _IOFBF, 1024); //set buffer to stdout

    hashmap_stats(&h);

    /* reset stdout */
    freopen("output_file", "a", stdout); //redirect stdout to null again
    dup2(stdout_save, STDOUT_FILENO); //restore the previous state of stdout
    setvbuf(stdout, NULL, _IONBF, 0); //disable buffer to print to screen instantly

    // Not sure this is necessary, but it cleans it up
    remove("output_file");

    mu_assert_not_null(buffer);
    mu_assert_string_eq("HashMap:\n\
    Number Nodes: 262144\n\
    Used Nodes: 55000\n\
    Fullness: 20.980835%\n\
    Average O(n): 1.041344\n\
    Average Used O(n): 1.197055\n\
    Max O(n): 9\n\
    Max Consecutive Buckets Used: 11\n\
    Number Hash Collisions: 0\n\
    Number Index Collisions: 7656\n\
    Size on disk (bytes): 3857184\n", buffer);
}

MU_TEST(test_hashmap_fullness) {
    /* on empty */
    mu_assert_double_eq(0.0, hashmap_get_fullness(&h));

    for (int i = 0; i < 3000; ++i) {
        char key[15] = {0};
        char val[15] = {0};
        snprintf(key, sizeof(key), "%d", i);
        snprintf(val, 15, "%d-v", i);
        hashmap_set(&h, key, val);
    }

    mu_assert_double_eq(18.310546875, hashmap_get_fullness(&h));
}

/*******************************************************************************
*   Regression tests
*******************************************************************************/
MU_TEST(test_remove_wrapped_probe_run) {
    /* removing a key used to strand the keys of its probe run that had
       wrapped around to the start of the table */
    HashMap t;
    static int va = 1, vb = 2;
    hashmap_init_alt(&t, 8, hash_seven);
    hashmap_set(&t, "a", &va);   /* slot 7 */
    hashmap_set(&t, "b", &vb);   /* wraps to slot 0 (a third key would grow the table) */
    hashmap_remove(&t, "a");
    mu_assert(hashmap_get(&t, "b") == &vb, "b lost after removing a");
    mu_assert_int_eq(1, t.used_nodes);
    hashmap_destroy(&t);
}

MU_TEST(test_init_zero_size) {
    /* 0 slots used to divide by zero on the first operation */
    HashMap t;
    mu_assert_int_eq(HASHMAP_SUCCESS, hashmap_init_alt(&t, 0, NULL));
    hashmap_set_int(&t, "x", 1);
    hashmap_set_int(&t, "y", 2);
    mu_assert_int_eq(2, *(int*)hashmap_get(&t, "y"));
    mu_assert_int_eq(2, t.used_nodes);
    hashmap_destroy(&t);
}

MU_TEST(test_overwrite_library_value_with_caller_pointer) {
    /* the "library frees it" flag used to stay set after overwriting with a
       caller-owned pointer, so destroy freed the caller's memory */
    static int mine = 42;
    hashmap_set_int(&h, "k", 1);
    void* ret = hashmap_set(&h, "k", &mine);
    mu_assert(ret == &mine, "returns the new value");
    mu_assert(hashmap_get(&h, "k") == &mine, "stores the caller's pointer");
    /* teardown destroys the map: it must not free &mine (ASan would report it) */
}

MU_TEST(test_overwrite_caller_pointer_with_library_value) {
    /* the reverse used to leak the library-allocated value */
    static int mine = 42;
    hashmap_set(&h, "k", &mine);
    int* v = hashmap_set_int(&h, "k", 7);
    mu_assert(v != NULL && *v == 7, "returns the library copy");
    mu_assert_int_eq(7, *(int*)hashmap_get(&h, "k"));
    /* teardown must free the library copy (LeakSanitizer would report it) */
}

MU_TEST(test_set_same_pointer_twice) {
    /* setting the same library-owned pointer again used to free it and then
       store the freed pointer */
    int* p = (int*)malloc(sizeof(int));
    *p = 5;
    hashmap_set_alt(&h, "k", p);
    hashmap_set_alt(&h, "k", p);
    mu_assert_int_eq(5, *(int*)hashmap_get(&h, "k"));  /* ASan: use-after-free before the fix */
}

MU_TEST(test_destroy_twice) {
    /* destroy used to leave number_nodes set, so a second destroy walked the
       freed array */
    HashMap t;
    hashmap_init(&t);
    hashmap_set_int(&t, "x", 1);
    hashmap_destroy(&t);
    hashmap_destroy(&t);
    mu_assert_int_eq(0, t.number_nodes);
}

MU_TEST(test_remove_null_value) {
    /* remove used to treat a NULL value as "not present", so the key stayed */
    hashmap_set(&h, "k", NULL);
    mu_assert_int_eq(1, h.used_nodes);
    mu_assert(hashmap_remove(&h, "k") == NULL, "returns the NULL value");
    mu_assert_int_eq(0, h.used_nodes);
    hashmap_set_int(&h, "k", 3);  /* re-adding makes a single new entry */
    mu_assert_int_eq(1, h.used_nodes);
    mu_assert_int_eq(3, *(int*)hashmap_get(&h, "k"));
}

MU_TEST(test_random_set_remove_with_collisions) {
    /* long, wrapping probe runs on a small table, checked against a model */
    HashMap t;
    hashmap_init_alt(&t, 2, hash_poor);
    int present[200];
    unsigned int seed = 42, step;
    int bad = 0, i;
    for (i = 0; i < 200; ++i)
        present[i] = -1;
    for (step = 0; step < 20000 && !bad; ++step) {
        seed = seed * 1103515245u + 12345u;
        int k = (int)((seed >> 8) % 200);
        char key[16];
        snprintf(key, sizeof(key), "key%d", k);
        if ((seed >> 20) & 1) {
            int* v = hashmap_set_int(&t, key, (int)step);
            bad |= v == NULL;
            present[k] = (int)step;
        } else {
            hashmap_remove(&t, key);
            present[k] = -1;
        }
    }
    uint64_t count = 0;
    for (i = 0; i < 200 && !bad; ++i) {
        char key[16];
        snprintf(key, sizeof(key), "key%d", i);
        int* v = (int*)hashmap_get(&t, key);
        bad |= (present[i] < 0) ? (v != NULL) : (v == NULL || *v != present[i]);
        count += present[i] >= 0;
    }
    bad |= t.used_nodes != count;
    hashmap_destroy(&t);
    mu_assert(bad == 0, "hashmap disagreed with the model");
}

/*******************************************************************************
*   Testsuite
*******************************************************************************/
MU_TEST_SUITE(test_suite) {
    MU_SUITE_CONFIGURE(&test_setup, &test_teardown);

    /* setup */
    MU_RUN_TEST(test_default_setup);
    MU_RUN_TEST(test_non_default_setup);

    /* utility setters */
    MU_RUN_TEST(test_hashmap_set_int);
    MU_RUN_TEST(test_hashmap_set_long);
    MU_RUN_TEST(test_hashmap_set_float);
    MU_RUN_TEST(test_hashmap_set_double);
    MU_RUN_TEST(test_hashmap_set_string);

    /* setters */
    MU_RUN_TEST(test_hashmap_set);
    MU_RUN_TEST(test_hashmap_set_alt);

    /* getters */
    MU_RUN_TEST(test_hashmap_get);
    MU_RUN_TEST(test_hashmap_get_changed);
    MU_RUN_TEST(test_hashmap_get_not_found);

    /* remove */
    MU_RUN_TEST(test_hashmap_remove);
    MU_RUN_TEST(test_hashmap_remove_mallocd);

    /* keys */
    MU_RUN_TEST(test_hashmap_keys);

    /* statistics */
    MU_RUN_TEST(test_hashmap_stat);
    MU_RUN_TEST(test_hashmap_fullness);

    /* regressions */
    MU_RUN_TEST(test_remove_wrapped_probe_run);
    MU_RUN_TEST(test_init_zero_size);
    MU_RUN_TEST(test_overwrite_library_value_with_caller_pointer);
    MU_RUN_TEST(test_overwrite_caller_pointer_with_library_value);
    MU_RUN_TEST(test_set_same_pointer_twice);
    MU_RUN_TEST(test_destroy_twice);
    MU_RUN_TEST(test_remove_null_value);
    MU_RUN_TEST(test_random_set_remove_with_collisions);
}


int main(void) {

    MU_RUN_SUITE(test_suite);
    MU_REPORT();
    printf("Number failed tests: %d\n", minunit_fail);
    return minunit_fail;
}
