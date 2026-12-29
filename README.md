# hashmap

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](https://opensource.org/licenses/MIT)
[![GitHub release](https://img.shields.io/github/v/release/barrust/hashmap.svg)](https://github.com/barrust/hashmap/releases)
[![C/C++ CI](https://github.com/barrust/hashmap/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/barrust/hashmap/actions/workflows/ci.yml)
[![codecov](https://codecov.io/gh/barrust/hashmap/branch/main/graph/badge.svg)](https://codecov.io/gh/barrust/hashmap)

Hashmap implementation written in **C**

Hashmaps are a key value store with quick look up times. The hashmap_stats()
function will provide a summary of the current lookup times including average,
worst case key not found, and worst case key found.

This hashmap implementation is a simple and, generally, quick method to include
a hashmap in C programs. It was developed to provide a basis for testing and
benchmarking performance along with providing a purposeful, low overhead
library.

To use the library, copy the `src/hashmap.h` and `src/hashmap.c` files into your
project, compile and link the library, and include it where needed.

**NOTE:** The key is of type `char*` as in a `c-string`

## License
MIT 2016

## Usage:
``` c
#include "hashmap.h"

HashMap h;
hashmap_init(&h);

hashmap_set_string(&h, "google", "search engine, android, web ads");
hashmap_set_string(&h, "facebook", "social media site");
hashmap_set_string(&h, "twitter", "the sound of little birds");

char* tmp = (char*)hashmap_get(&h, "google");
if (tmp == NULL) {
    printf("'google' was not in the hashmap\n");
} else {
    printf("key: test\tvalue: %s\n", tmp);
    hashmap_set_string(&h, "google", "search engine, android, web ads, and automobiles");
}

hashmap_stats(&h);
hashmap_destroy(&h);
```

## Thread safety

The hashmap does no locking of its own: the caller decides how threads share
it. The rules are:

* `hashmap_get`, `hashmap_keys`, `hashmap_number_keys`,
  `hashmap_get_fullness` and `hashmap_stats` only read the hashmap. Any
  number of threads can call these at the same time, **as long as no thread
  is changing that hashmap**.
* Everything else changes the hashmap (the `hashmap_set*` functions,
  `hashmap_remove`, `hashmap_clear`, `hashmap_destroy`). Setting can grow the
  table and removing moves nodes, so while one thread is changing a hashmap
  no other thread may use it at all, even `hashmap_get`.
* Different hashmaps are independent: threads can change different hashmaps
  at the same time without any locking.
* A value returned by `hashmap_get` is only valid until that key is
  overwritten or removed (or the hashmap is cleared or destroyed), since the
  hashmap may free it. Keep the lock while using it if other threads can do
  that.

For **OpenMP** code, guard the changes with a critical section (or a lock):

``` c
#include <stdio.h>
#include "hashmap.h"

int main(void) {
    HashMap h;
    hashmap_init(&h);
    int i;
    #pragma omp parallel for
    for (i = 0; i < 500000; i++) {
        char key[32];
        snprintf(key, sizeof(key), "%d", i);  /* expensive work: outside the lock */
        #pragma omp critical (hashmap_lock)
        hashmap_set_int(&h, key, i);
    }
    hashmap_destroy(&h);
    return 0;
}
```

Setting a key is fast (tens of nanoseconds) and only one thread can change a
hashmap at a time, so extra threads don't make setting itself faster; they
help when producing the keys or values is the expensive part. Keep that work
outside the critical section, as above.

## Required Compile Flags:
None

## Development

* `make test` builds the test suite and `make runtests` runs it
* `make sanitize` builds the tests with AddressSanitizer and UndefinedBehaviorSanitizer (then `make runtests`)
* `make test-alloc` runs the allocation-failure tests: every allocation the library makes is made to fail in turn, under the sanitizers
* `make check-headers` checks that the public header compiles on its own
* `make bench` builds and runs the benchmarks in `./benchmarks`

### Future Enhancements:
* Allow for sorting from the `hashmap_keys` function
