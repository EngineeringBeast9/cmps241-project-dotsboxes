CC = cc
CPPFLAGS ?= -Iinclude
CFLAGS ?= -std=c11 -O2 -g -Wall -Wextra -Wpedantic -Werror
LDFLAGS ?=
LDLIBS ?= -pthread
BUILD := build
SRC := $(wildcard src/*.c)
OBJ := $(patsubst src/%.c,$(BUILD)/%.o,$(SRC))
CORE := src/board.c src/input.c src/bot.c

.PHONY: all clean test unit-test integration-test sanitize valgrind gdb-check
all: dots

dots: $(OBJ)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(BUILD)/%.o: src/%.c | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -pthread -MMD -MP -c $< -o $@

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/test_core: tests/test_core.c $(CORE) $(wildcard include/*.h) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o $@ tests/test_core.c $(CORE) $(LDLIBS)

unit-test: $(BUILD)/test_core
	./$(BUILD)/test_core

integration-test: dots
	python3 tests/test_cli.py ./dots

test: unit-test integration-test

sanitize: | $(BUILD)
	$(CC) $(CPPFLAGS) -std=c11 -O1 -g -Wall -Wextra -Wpedantic -Werror -fsanitize=address,undefined -fno-omit-frame-pointer -o $(BUILD)/test_sanitize tests/test_core.c $(CORE) $(LDLIBS)
	ASAN_OPTIONS=detect_leaks=1 ./$(BUILD)/test_sanitize
	$(CC) $(CPPFLAGS) -std=c11 -O1 -g -Wall -Wextra -Wpedantic -Werror -fsanitize=address,undefined -fno-omit-frame-pointer -o $(BUILD)/dots_sanitize $(SRC) $(LDLIBS)
	ASAN_OPTIONS=detect_leaks=1 python3 tests/test_cli.py ./$(BUILD)/dots_sanitize

valgrind: dots $(BUILD)/test_core
	valgrind --leak-check=full --show-leak-kinds=all --errors-for-leak-kinds=all --error-exitcode=1 ./$(BUILD)/test_core
	printf '2\n0 0 0 1\nq\n0\n' | valgrind --leak-check=full --show-leak-kinds=all --errors-for-leak-kinds=all --error-exitcode=1 ./dots

gdb-check: $(BUILD)/test_core
	gdb -q -batch -ex 'break board_apply' -ex run -ex 'print *board' -ex backtrace -ex 'disable 1' -ex continue --args ./$(BUILD)/test_core

clean:
	rm -f dots $(OBJ) $(OBJ:.o=.d) $(BUILD)/test_core $(BUILD)/test_sanitize $(BUILD)/dots_sanitize

-include $(OBJ:.o=.d)
