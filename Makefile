CC := gcc
CFLAGS := -Wall -Wextra -g -I. -I../os_programs -Isrc -Icomponents
LDFLAGS := -lpthread

BIN_DIR := bin
BUILD_DIR := build

TARGET := $(BIN_DIR)/scheduler
KERNAL_TEST := $(BIN_DIR)/kernal_test

all: dirs $(TARGET)

dirs:
	@mkdir -p $(BIN_DIR) $(BUILD_DIR)

OBJECTS := $(BUILD_DIR)/main.o $(BUILD_DIR)/tcb_v2.o $(BUILD_DIR)/context_switch.o
KERNAL_TEST_OBJS := $(BUILD_DIR)/kernal_test.o $(BUILD_DIR)/tcb_v2.o $(BUILD_DIR)/hal.o $(BUILD_DIR)/context_switch.o

$(TARGET): $(OBJECTS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(KERNAL_TEST): $(KERNAL_TEST_OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(BUILD_DIR)/%.o: %.c | dirs
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD_DIR)/%.o: src/%.c | dirs
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD_DIR)/%.o: components/%.c | dirs
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD_DIR)/%.o: tests/%.c | dirs
	$(CC) $(CFLAGS) -c -o $@ $<

$(BUILD_DIR)/%.o: %.S | dirs
	$(CC) $(CFLAGS) -c -o $@ $<

run: all
	./$(TARGET)

kernal_test_run: dirs $(KERNAL_TEST)
	./$(KERNAL_TEST) churn

clean:
	rm -rf $(BUILD_DIR) $(BIN_DIR)

.PHONY: all run clean dirs kernal_test_run
