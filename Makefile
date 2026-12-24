CFLAGS   ?= -O2
CFLAGS   += -std=c11 -Wall -Wextra -Wpedantic
CPPFLAGS += -D_POSIX_C_SOURCE=200809L -Iinclude -iquote src -Ithird_party/cjson

ifeq ($(SANITIZE),1)
CFLAGS  += -g -fsanitize=address,undefined -fno-omit-frame-pointer
LDFLAGS += -fsanitize=address,undefined
endif

LIB_SRC  = $(filter-out src/cli.c,$(wildcard src/*.c)) $(wildcard third_party/cjson/*.c)
LIB_OBJ  = $(LIB_SRC:.c=.o)
HEADERS  = $(wildcard include/*.h src/*.h third_party/cjson/*.h)
TESTS    = $(patsubst %.c,%,$(wildcard tests/test_*.c))
EXAMPLES = $(patsubst %.c,%,$(wildcard examples/*.c))
CLI      = $(if $(wildcard src/cli.c),bpetok)

.PHONY: all test clean

all: libbpetok.a $(CLI) $(EXAMPLES)

libbpetok.a: $(LIB_OBJ)
	$(AR) rcs $@ $^

bpetok: src/cli.o libbpetok.a
	$(CC) $(LDFLAGS) -o $@ $^

tests/%: tests/%.c tests/test_runner.h libbpetok.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o $@ $< libbpetok.a

examples/%: examples/%.c libbpetok.a
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o $@ $< libbpetok.a

%.o: %.c $(HEADERS)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

test: $(TESTS)
	@failed=0; for t in $(TESTS); do ./$$t || failed=1; done; exit $$failed

clean:
	$(RM) src/*.o third_party/cjson/*.o libbpetok.a bpetok bpetok.exe $(TESTS) $(EXAMPLES) \
	      $(TESTS:=.exe) $(EXAMPLES:=.exe)
