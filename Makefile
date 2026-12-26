CC := gcc
CFLAGS := -std=c11 -Wall -Wextra -Wpedantic -Iinclude -O2
LDFLAGS :=

LIB_SRCS := \
	src/base_span.c \
	src/base_ast.c \
	src/base_comp_base.c \
	src/base_elements.c \
	src/base_registry.c \
	src/base_layout.c \
	src/base_frontend_indent.c

VIEWER_BIN := build/base_viewer
TEST_BIN := build/base_test

.PHONY: all test e2e clean

all: $(VIEWER_BIN) $(TEST_BIN)

build:
	mkdir -p build

$(VIEWER_BIN): $(LIB_SRCS) viewer/base_viewer.c | build
	$(CC) $(CFLAGS) -o $@ $(LIB_SRCS) viewer/base_viewer.c $(LDFLAGS)

$(TEST_BIN): $(LIB_SRCS) tests/base_test.c | build
	$(CC) $(CFLAGS) -o $@ $(LIB_SRCS) tests/base_test.c $(LDFLAGS)

test: $(TEST_BIN)
	./$(TEST_BIN)

e2e: $(VIEWER_BIN)
	./tests/e2e_test.sh

clean:
	rm -rf build
