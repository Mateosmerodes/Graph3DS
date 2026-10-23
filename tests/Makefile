# Pruebas automatizadas del motor en el PC (gcc del host).
# Uso: make -C tests run
CC      := gcc
CFLAGS  := -std=gnu11 -O1 -g -Wall -Wextra -Wno-unused-parameter -I../src -I. -DG3_HOST_TEST -MMD -MP
LDLIBS  := -lm
BUILD   := build

CORE_SRC := $(wildcard ../src/core/*.c) $(wildcard ../src/parser/*.c) $(wildcard ../src/math/*.c) \
            $(wildcard ../src/graph2d/plot2d.c) $(wildcard ../src/graph3d/surface.c) ../src/graph3d/curve.c \
            $(wildcard ../src/storage/*.c) ../src/ui/editor.c ../src/ui/catalog.c
TEST_SRC := $(wildcard *.c)

OBJS := $(patsubst ../src/%.c,$(BUILD)/src/%.o,$(CORE_SRC)) $(patsubst %.c,$(BUILD)/t/%.o,$(TEST_SRC))

.PHONY: run clean
run: $(BUILD)/g3tests
	@./$(BUILD)/g3tests | tee results.txt

$(BUILD)/g3tests: $(OBJS)
	$(CC) -o $@ $^ $(LDLIBS)

$(BUILD)/src/%.o: ../src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/t/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -rf $(BUILD)

-include $(OBJS:.o=.d)
