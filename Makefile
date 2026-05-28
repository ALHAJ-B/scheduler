CC := gcc
CFLAGS := -Wall -Wextra -g -I../os_programs -Isrc
LDFLAGS := -lpthread

TARGET := scheduler
SOURCES := main.c src/tcb_v2.c ../os_programs/allocator/allocator.c ../os_programs/allocator/allocator_helpers.c
HEADERS := src/tcb_v2.h src/tcb.h ../os_programs/alloc_interface.h
OBJECTS := main.o tcb_v2.o tcb_v2_compat.o context_switch.o allocator.o allocator_helpers.o

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

main.o: main.c $(HEADERS)
	$(CC) $(CFLAGS) -c -o $@ $<

tcb_v2.o: src/tcb_v2.c $(HEADERS)
	$(CC) $(CFLAGS) -c -o $@ $<

tcb_v2_compat.o: src/tcb_v2_compat.c src/tcb.h
	$(CC) $(CFLAGS) -c -o $@ $<

context_switch.o: context_switch.S
	$(CC) $(CFLAGS) -c -o $@ $<

test_v2.o: src/test_v2.c src/tcb_v2.h
	$(CC) $(CFLAGS) -c -o $@ $<

run_v2: test_v2.o tcb_v2.o context_switch.o allocator.o allocator_helpers.o
	$(CC) $(CFLAGS) -o test_v2 $^ $(LDFLAGS)

allocator.o: ../os_programs/allocator/allocator.c
	$(CC) $(CFLAGS) -DALLOCATOR_NO_MAIN -c -o $@ $<

allocator_helpers.o: ../os_programs/allocator/allocator_helpers.c
	$(CC) $(CFLAGS) -c -o $@ $<

run: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(OBJECTS) $(TARGET)

.PHONY: all run clean
