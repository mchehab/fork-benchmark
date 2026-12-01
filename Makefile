CC ?= cc
CFLAGS ?= -O2 -Wall -Wextra -Werror -std=c11 -pthread
SOURCE := src/forks_test.c
BIN_DIR := bin
LS_STATIC := $(BIN_DIR)/ls-static

.PHONY: all clean

all: \
	$(LS_STATIC) \
	$(BIN_DIR)/forks_test-fork-dynamic \
	$(BIN_DIR)/forks_test-fork-static \
	$(BIN_DIR)/forks_test-posix_spawn-dynamic \
	$(BIN_DIR)/forks_test-posix_spawn-static \
	$(BIN_DIR)/forks_test-vfork-dynamic \
	$(BIN_DIR)/forks_test-vfork-static

$(BIN_DIR):
	mkdir -p $@

$(LS_STATIC): src/ls_static.c | $(BIN_DIR)
	$(CC) $(CFLAGS) -static -o $@ $<

$(BIN_DIR)/forks_test-fork-dynamic: $(SOURCE) | $(BIN_DIR)
	$(CC) $(CFLAGS) -DFORKS_FORK -DFORKS_DYNAMIC -o $@ $<

$(BIN_DIR)/forks_test-fork-static: $(SOURCE) $(LS_STATIC) | $(BIN_DIR)
	$(CC) $(CFLAGS) -static -DFORKS_FORK -DFORKS_STATIC -o $@ $<

$(BIN_DIR)/forks_test-posix_spawn-dynamic: $(SOURCE) | $(BIN_DIR)
	$(CC) $(CFLAGS) -DFORKS_POSIX_SPAWN -DFORKS_DYNAMIC -o $@ $<

$(BIN_DIR)/forks_test-posix_spawn-static: $(SOURCE) $(LS_STATIC) | $(BIN_DIR)
	$(CC) $(CFLAGS) -static -DFORKS_POSIX_SPAWN -DFORKS_STATIC -o $@ $<

$(BIN_DIR)/forks_test-vfork-dynamic: $(SOURCE) | $(BIN_DIR)
	$(CC) $(CFLAGS) -DFORKS_VFORK -DFORKS_DYNAMIC -o $@ $<

$(BIN_DIR)/forks_test-vfork-static: $(SOURCE) $(LS_STATIC) | $(BIN_DIR)
	$(CC) $(CFLAGS) -static -DFORKS_VFORK -DFORKS_STATIC -o $@ $<

clean:
	rm -rf $(BIN_DIR)
