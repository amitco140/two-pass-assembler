CC = gcc
CFLAGS = -Wall -ansi -pedantic -Iinclude

TARGET = assembler
BUILD_DIR = build

SOURCES = \
	src/main.c \
	src/assembler/assembler.c \
	src/common/diagnostics.c \
	src/common/memory_image.c \
	src/common/label.c \
	src/common/text_utils.c \
	src/common/symbol_table.c \
	src/first_pass/first_pass.c \
	src/preprocessor/preprocessor.c \
	src/common/reserved_words.c \
	src/common/macro_table.c \
	src/second_pass/second_pass.c

OBJECTS = $(SOURCES:src/%.c=$(BUILD_DIR)/%.o)
DEPENDENCIES = $(OBJECTS:.o=.d)

.PHONY: all clean test

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CC) $(CFLAGS) -o $@ $(OBJECTS)

$(BUILD_DIR)/%.o: src/%.c
	mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

-include $(DEPENDENCIES)

clean:
	rm -rf $(BUILD_DIR) $(TARGET)

test: $(TARGET)
	sh tests/run_test.sh
