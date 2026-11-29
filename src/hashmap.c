/*******************************************************************************
***
***     Author: Tyler Barrus
***     email:  barrust@gmail.com
***
***     Version: 0.8.1
***
***     License: MIT 2015
***
*******************************************************************************/
#include <stdlib.h>         /* malloc, etc */
#include <stdio.h>          /* printf */
#include <string.h>         /* strcmp, strlen, memcpy */
#include "hashmap.h"


#define MAX_FULLNESS_PERCENT 0.25       /* arbitrary */


/*******************************************************************************
***        PRIVATE FUNCTIONS
*******************************************************************************/
static uint64_t default_hash(const char *key);
static inline float __get_fullness(const HashMap *h);
static inline int __calc_big_o(uint64_t num_nodes, uint64_t i, uint64_t idx);
static int   __grow(HashMap *h);
static void  __relayout_after_remove(HashMap *h, uint64_t index);
static void* __get_node(const HashMap *h, const char *key, uint64_t hash, uint64_t *i, int *error);
static int   __assign_node(HashMap *h, const char *key, void *value, short mallocd, uint64_t i, uint64_t hash);
static int   __hashmap_store(HashMap *h, const char *key, void *value, short mallocd, void **ret);
static void* __hashmap_set(HashMap *h, const char *key, void *value, short mallocd);
static void  __calc_stats(const HashMap *h, uint64_t *worst_case, uint64_t *max_big_o, float *avg_big_o, float *avg_used_big_o, unsigned int *hash, unsigned int *idx);
static int   __cmp_uint64(const void *a, const void *b);

/*******************************************************************************
***        FUNCTION DEFINITIONS
*******************************************************************************/

int hashmap_init_alt(HashMap *h,  uint64_t num_els, hashmap_hash_function hash_function) {
    if (num_els == 0)
        num_els = 1;  /* 0 slots would divide by zero on the first operation */
    h->nodes = (hashmap_node**)calloc(num_els, sizeof(hashmap_node*));
    if (h->nodes == NULL) {return HASHMAP_FAILURE;}
    h->number_nodes = num_els;
    h->used_nodes = 0;
    h->hash_function = (hash_function == NULL) ? &default_hash : hash_function;
    return HASHMAP_SUCCESS;
}

void hashmap_destroy(HashMap *h) {
    hashmap_clear(h);
    free(h->nodes);
    h->nodes = NULL;
    h->number_nodes = 0;
    h->used_nodes = 0;
    h->hash_function = NULL;
}

void hashmap_clear(HashMap *h) {
    uint64_t i;
    for (i = 0; i < h->number_nodes; ++i) {
        if (h->nodes[i] != NULL) {  /* the key is part of the node's allocation */
            if (h->nodes[i]->mallocd == 0) {
                free(h->nodes[i]->value);
            }
            free(h->nodes[i]);
            h->nodes[i] = NULL;
        }
    }
    h->used_nodes = 0;
}

void* hashmap_set(HashMap *h, const char *key, void *value) {
    return __hashmap_set(h, key, value, -1);
}

void* hashmap_set_alt(HashMap *h, const char *key, void * value) {
    return __hashmap_set(h, key, value, 0);
}

void* hashmap_get(const HashMap *h, const char *key) {
    uint64_t i, hash = h->hash_function(key);
    int e;
    i = hash % h->number_nodes;
    return __get_node(h, key, hash, &i, &e);
}

void* hashmap_remove(HashMap *h, const char *key) {
    uint64_t i, hash = h->hash_function(key);
    i = hash % h->number_nodes;
    int e;
    void* ret = __get_node(h, key, hash, &i, &e);
    if (e == 0 && h->nodes[i] != NULL) {  /* found, even if its value is NULL */
        if (h->nodes[i]->mallocd == 0) {
            free(h->nodes[i]->value);
            ret = NULL;
        }
        free(h->nodes[i]);
        h->nodes[i] = NULL;
        h->used_nodes--;
        __relayout_after_remove(h, i);
    }
    return ret;
}

float hashmap_get_fullness(const HashMap *h) {
    return __get_fullness(h) * 100.0;
}

void hashmap_stats(const HashMap *h) {
    uint64_t max, wc;
    float avg, avg_used;
    unsigned int hc, ic;
    __calc_stats(h, &wc, &max, &avg, &avg_used, &hc, &ic);
    /* size is the size of a single hashmap
       plus the size of the array of pointers
       plus the size of the number of allocated nodes
       NOTE: this does NOT include the key and value sizes */
    uint64_t size = sizeof(HashMap) + (sizeof(hashmap_node*) * h->number_nodes) + (sizeof(hashmap_node) * h->used_nodes);
    printf("HashMap:\n\
    Number Nodes: %" PRIu64 "\n\
    Used Nodes: %" PRIu64 "\n\
    Fullness: %f%%\n\
    Average O(n): %f\n\
    Average Used O(n): %f\n\
    Max O(n): %" PRIu64 "\n\
    Max Consecutive Buckets Used: %" PRIu64 "\n\
    Number Hash Collisions: %d\n\
    Number Index Collisions: %d\n\
    Size on disk (bytes): %" PRIu64 "\n", h->number_nodes, h->used_nodes,
    __get_fullness(h) * 100.0, avg, avg_used, max, wc, hc, ic, size);
}

char** hashmap_keys(const HashMap *h) {
    char** keys = (char**)calloc(h->used_nodes + 1, sizeof(char*));  /* +1: never a 0-byte allocation */
    if (keys == NULL)
        return NULL;
    uint64_t i, j = 0;
    for (i = 0; i < h->number_nodes; ++i) {
        if (h->nodes[i] != NULL) {
            size_t len = strlen(h->nodes[i]->key);
            keys[j] = (char*)calloc(len + 1, sizeof(char));
            if (keys[j] == NULL) {  /* out of memory: free what was copied */
                while (j > 0)
                    free(keys[--j]);
                free(keys);
                return NULL;
            }
            memcpy(keys[j], h->nodes[i]->key, len);
            ++j;
        }
    }
    return keys;
}

/*******************************************************************************
***        UTILITY INSERTS
*******************************************************************************/

/*  Store a library-allocated copy of a value (freed by the hashmap); returns
    the copy, or NULL (freeing the copy) if it can't be stored */
static void* __set_copy(HashMap *h, const char *key, const void *value, size_t size) {
    void *ptr = malloc(size);
    if (ptr == NULL)
        return NULL;
    memcpy(ptr, value, size);
    void *ret;
    if (__hashmap_store(h, key, ptr, 0, &ret) != HASHMAP_SUCCESS) {
        free(ptr);
        return NULL;
    }
    return ptr;
}

int* hashmap_set_int(HashMap *h, const char *key, const int value) {
    return (int*)__set_copy(h, key, &value, sizeof(value));
}

long* hashmap_set_long(HashMap *h, const char *key, const long value) {
    return (long*)__set_copy(h, key, &value, sizeof(value));
}

char* hashmap_set_string(HashMap *h, const char *key, const char *value) {
    return (char*)__set_copy(h, key, value, strlen(value) + 1);
}

float* hashmap_set_float(HashMap *h, const char *key, const float value) {
    return (float*)__set_copy(h, key, &value, sizeof(value));
}

double* hashmap_set_double(HashMap *h, const char *key, const double value) {
    return (double*)__set_copy(h, key, &value, sizeof(value));
}

/*******************************************************************************
***        PRIVATE FUNCTIONS
*******************************************************************************/
static uint64_t default_hash(const char *key) { // FNV-1a hash (http://www.isthe.com/chongo/tech/comp/fnv/)
    uint64_t h = 14695981039346656037ULL; // FNV_OFFSET 64 bit
    const unsigned char *c;
    for (c = (const unsigned char*)key; *c != '\0'; ++c) {  // one pass, no strlen
        h = h ^ *c;
        h = h * 1099511628211ULL; // FNV_PRIME 64 bit
    }
    return h;
}

/*  Double the table: build the new array and move each node's pointer into
    its slot there. On allocation failure the hashmap is left unchanged. */
static int __grow(HashMap *h) {
    uint64_t num_els = h->number_nodes * 2;
    hashmap_node** nodes = (hashmap_node**)calloc(num_els, sizeof(hashmap_node*));
    if (nodes == NULL)
        return HASHMAP_FAILURE;
    uint64_t i;
    for (i = 0; i < h->number_nodes; ++i) {
        hashmap_node* node = h->nodes[i];
        if (node == NULL)
            continue;
        uint64_t idx = node->hash % num_els;
        while (nodes[idx] != NULL)  // keys are unique, so just find the first open slot
            idx = (idx + 1 == num_els) ? 0 : idx + 1;
        nodes[idx] = node;
    }
    free(h->nodes);
    h->nodes = nodes;
    h->number_nodes = num_els;
    return HASHMAP_SUCCESS;
}

/*  After the node at `index` was removed, re-place each following node in the
    same probe run (up to the next empty slot, wrapping around the end of the
    table) so lookups that probed past `index` still find them. */
static void __relayout_after_remove(HashMap *h, uint64_t index) {
    uint64_t i = (index + 1 == h->number_nodes) ? 0 : index + 1;
    while (h->nodes[i] != NULL) {
        hashmap_node* node = h->nodes[i];
        h->nodes[i] = NULL;
        uint64_t idx;
        int error;
        __get_node(h, node->key, node->hash, &idx, &error);  // first open slot for it
        h->nodes[idx] = node;
        i = (i + 1 == h->number_nodes) ? 0 : i + 1;
    }
}

static void* __get_node(const HashMap *h, const char *key, uint64_t hash, uint64_t *i, int *error) {
    *error = 0; // no errors
    uint64_t idx = *i = hash % h->number_nodes;
    while (1) {
        if (h->nodes[*i] == NULL) { //not found
            return NULL;
        } else if (h->nodes[*i]->hash == hash && strcmp(key, h->nodes[*i]->key) == 0) {  // one pass over the key
            return  h->nodes[*i]->value;
        } else {
            // lets see if we need to continue or if we have already gone all the way around
            *i = (*i + 1 == h->number_nodes) ? 0 : *i + 1;
            if (*i == idx) {    // This can only have this happen if there are NO open locations
                *error = -1;    // which signifies that the hashmap is full
                return NULL;
            }
        }
    }
}

/*  Insert or update `key`. Returns HASHMAP_SUCCESS / HASHMAP_FAILURE; on
    success *ret is what hashmap_set returns: the replaced value if it was
    caller-owned (so the caller can free it), otherwise the new value. */
static int __hashmap_store(HashMap *h, const char *key, void *value, short mallocd, void **ret) {
    // check to see if we need to expand the hashmap; if growing fails, keep
    // going: the insert still works until the table is actually full
    if (__get_fullness(h) >= MAX_FULLNESS_PERCENT)
        __grow(h);
    uint64_t hash = h->hash_function(key);
    uint64_t i;
    int error;
    __get_node(h, key, hash, &i, &error);
    if (error == -1) {
        fprintf(stderr, "Error: Unable to insert due to the hashmap being full\n");
        return HASHMAP_FAILURE;
    }
    if (h->nodes[i] != NULL) {  // update an existing key
        hashmap_node* node = h->nodes[i];
        *ret = value;
        if (node->mallocd != 0)
            *ret = node->value;         // caller-owned: hand the old value back
        else if (node->value != value)
            free(node->value);          // library-owned: free it (unless it's being set again)
        node->value = value;
        node->mallocd = mallocd;        // the new value decides who frees it
        return HASHMAP_SUCCESS;
    }
    if (__assign_node(h, key, value, mallocd, i, hash) != HASHMAP_SUCCESS)
        return HASHMAP_FAILURE;
    *ret = value;
    return HASHMAP_SUCCESS;
}

static void* __hashmap_set(HashMap *h, const char *key, void *value, short mallocd) {
    void *ret;
    if (__hashmap_store(h, key, value, mallocd, &ret) != HASHMAP_SUCCESS)
        return NULL;
    return ret;
}

static int __assign_node(HashMap *h, const char *key, void *value, short mallocd, uint64_t i, uint64_t hash) {
    /* one allocation: the key is stored (NUL-terminated) right after the node,
       halving allocations and keeping the key next to the node in memory */
    size_t len = strlen(key);
    hashmap_node* node = (hashmap_node*)malloc(sizeof(hashmap_node) + len + 1);
    if (node == NULL)
        return HASHMAP_FAILURE;
    node->key = (char*)(node + 1);
    memcpy(node->key, key, len + 1);
    node->value = value;
    node->hash = hash;
    node->mallocd = mallocd;
    h->nodes[i] = node;
    ++h->used_nodes;
    return HASHMAP_SUCCESS;
}

static inline float __get_fullness(const HashMap *h) {
    return h->used_nodes / (float) h->number_nodes;
}

static void __calc_stats(const HashMap *h, uint64_t *worst_case, uint64_t *max_big_o, float *avg_big_o, float *avg_used_big_o, unsigned int *hash, unsigned int *idx) {
    uint64_t sum = 0, max = 0, wc = 0, sum_used = 0;
    unsigned int hash_col = 0, idx_col = 0;
    if (h->used_nodes != 0) {
        uint64_t j = 0, cur = 0;
        uint64_t *hashes = (uint64_t*)calloc(h->used_nodes, sizeof(uint64_t));
        uint64_t *idxs = (uint64_t*)calloc(h->used_nodes, sizeof(uint64_t));
        int have_arrays = hashes != NULL && idxs != NULL;  /* else skip collision counts */
        for (uint64_t i = 0; i < h->number_nodes; ++i) {
            if (h->nodes[i] != NULL) {
                ++cur;
                uint64_t _idx = h->nodes[i]->hash % h->number_nodes;
                uint64_t O = __calc_big_o(h->number_nodes, i, _idx);
                sum_used += O;
                sum += O;
                if (O > max) {
                    max = O;
                }
                if (have_arrays) {
                    hashes[j] = h->nodes[i]->hash;
                    idxs[j] = _idx;
                }
                ++j;
            } else {
                sum += 1;
                if (wc < cur) { wc = cur; }
                cur = 0;
            }
        }

        // sort the results, then do some maths to see if there are actual collisions
        if (have_arrays) {
            qsort(hashes, h->used_nodes, sizeof(uint64_t), __cmp_uint64);
            qsort(idxs, h->used_nodes, sizeof(uint64_t), __cmp_uint64);
        }
        for (uint64_t i = 0; have_arrays && i < h->used_nodes - 1; ++i) {
            if(hashes[i] == hashes[i + 1]) {
                ++hash_col;
            }
            if(idxs[i] == idxs[i + 1]) {
                ++idx_col;
            }
        }
        free(hashes);
        free(idxs);
    }

    *worst_case = wc;
    *max_big_o = max;
    *avg_big_o = sum / ((float)h->number_nodes);
    if (h->used_nodes != 0) {
        *avg_used_big_o = sum_used / ((float)h->used_nodes);
    } else {
        *avg_used_big_o = 0;
    }

    *hash = hash_col;
    *idx = idx_col;
}

static inline int __calc_big_o(uint64_t num_nodes, uint64_t i, uint64_t idx) {
    return (i < idx) ? i + num_nodes - idx + 1 : 1 + i - idx;
}

static int __cmp_uint64(const void *a, const void *b) {
    uint64_t x = *(const uint64_t*)a, y = *(const uint64_t*)b;
    return (x > y) - (x < y);
}
