CC=gcc
COMPFLAGS=-Wall -Wpedantic -Winline -Wextra -Wno-long-long
DISTDIR=dist
SRCDIR=src
TESTDIR=tests

all: hashmap
	$(CC) $(DISTDIR)/hashmap.o $(TESTDIR)/hashmap_test.c -o ./dist/hmt $(COMPFLAGS) $(CCFLAGS)
	$(CC) $(DISTDIR)/hashmap.o $(TESTDIR)/update_test.c -o ./dist/ut $(COMPFLAGS) $(CCFLAGS)

hashmap:
	$(CC) -c $(SRCDIR)/hashmap.c -o $(DISTDIR)/hashmap.o $(COMPFLAGS) $(CCFLAGS)

debug: COMPFLAGS += -g
debug: all

release: COMPFLAGS += -O3
release: all

# build the tests with AddressSanitizer + UndefinedBehaviorSanitizer; any
# sanitizer report makes the test binary exit non-zero (use `make runtests`)
sanitize: COMPFLAGS += -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=undefined
sanitize: test

test: COMPFLAGS += --coverage
test: hashmap
	$(CC) $(DISTDIR)/hashmap.o $(TESTDIR)/testsuite.c $(CCFLAGS) $(COMPFLAGS) -o ./$(DISTDIR)/test -g -lm

# Allocation-failure tests: the library is compiled with tests/alloc_override.h
# force-included, so its malloc/calloc/realloc calls can be made to fail on
# demand, then tests/alloc_hashmap_test.c sweeps its operations under
# ASan/UBSan (LeakSanitizer on Linux). The harness (tests/alloc_fail.*,
# tests/alloc_override.h) is shared with barrust/c-utils.
ALLOCFLAGS=-g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=undefined
test-alloc:
	$(CC) $(ALLOCFLAGS) $(COMPFLAGS) $(CCFLAGS) -include $(TESTDIR)/alloc_override.h -c $(SRCDIR)/hashmap.c -o $(DISTDIR)/alloc-hashmap.o
	$(CC) $(ALLOCFLAGS) $(COMPFLAGS) $(CCFLAGS) $(DISTDIR)/alloc-hashmap.o $(TESTDIR)/alloc_fail.c $(TESTDIR)/alloc_hashmap_test.c -lm -o $(DISTDIR)/alloc_test
	./$(DISTDIR)/alloc_test

# The public header must compile on its own (include what it uses)
check-headers:
	$(CC) $(COMPFLAGS) $(CCFLAGS) -Wno-unused-function -fsyntax-only -x c $(SRCDIR)/hashmap.h
	@ echo "header compiles on its own"

# Build (with optimizations) and run the benchmarks in ./benchmarks
BENCHFLAGS=-O2
bench:
	$(CC) $(BENCHFLAGS) $(COMPFLAGS) $(CCFLAGS) benchmarks/hashmap_bench.c $(SRCDIR)/hashmap.c -lm -o $(DISTDIR)/bench
	./$(DISTDIR)/bench

runtests:
	@ if [ -f "./$(DISTDIR)/test" ]; then ./$(DISTDIR)/test; fi

clean:
	if [ -f "./$(DISTDIR)/hashmap.o" ]; then rm -r ./$(DISTDIR)/hashmap.o; fi
	if [ -f "./$(DISTDIR)/ut" ]; then rm -r ./$(DISTDIR)/ut; fi
	if [ -f "./$(DISTDIR)/hmt" ]; then rm -r ./$(DISTDIR)/hmt; fi
	if [ -f "./$(DISTDIR)/test" ]; then rm -rf ./$(DISTDIR)/*.gcno; fi
	if [ -f "./$(DISTDIR)/test" ]; then rm -rf ./$(DISTDIR)/*.gcda; fi
	if [ -f "./$(DISTDIR)/test" ]; then rm -r ./$(DISTDIR)/test; fi
	rm -f ./$(DISTDIR)/alloc-hashmap.o ./$(DISTDIR)/alloc_test ./$(DISTDIR)/bench
	rm -f ./*.gcno
	rm -f ./*.gcda
	rm -f ./*.gcov
