# Compiler settings
CC = gcc
CFLAGS = -Wall -Wextra -g -I./include -IUnity/src
LDFLAGS = -lsqlite3

# Unity pre-compiled library path
UNITY_LIB = lib/libunity.a

# Build directories
SRC_DIR = src
BUILD_DIR = build
TEST_DIR = test

# Main application sources
SRCS = $(wildcard $(SRC_DIR)/*.c) \
       $(wildcard $(SRC_DIR)/smtp/*.c) \
       $(wildcard $(SRC_DIR)/pop3/*.c)
OBJS = $(patsubst %.c,$(BUILD_DIR)/%.o,$(notdir $(SRCS)))

# Test sources
TEST_SRCS = $(TEST_DIR)/unit_tests.c \
            $(SRC_DIR)/pop3/pop3_parser.c \
            $(SRC_DIR)/database.c \
            $(SRC_DIR)/linkedlist.c \
            $(SRC_DIR)/pop3/pop3_session.c \
            $(SRC_DIR)/pop3/pop3_state_machine.c \
            $(SRC_DIR)/pop3/pop3_util.c \
            $(SRC_DIR)/smtp/smtp_state_machine.c \
            $(SRC_DIR)/smtp/smtp_session.c \
            $(SRC_DIR)/smtp/smtp_parser.c \
            $(SRC_DIR)/smtp/smtp_util.c

# Targets
TARGET = mailserver
TEST_TARGET = unit_tests

.PHONY: all clean test

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/%.o: $(SRC_DIR)/smtp/%.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/%.o: $(SRC_DIR)/pop3/%.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

test: $(TEST_TARGET)
$(TEST_TARGET): $(TEST_SRCS)
	$(CC) $(CFLAGS) -o $@ $^ $(UNITY_LIB) $(LDFLAGS)

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

clean:
	rm -rf $(BUILD_DIR) $(TARGET) $(TEST_TARGET)