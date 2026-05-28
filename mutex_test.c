#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include "src/tcb_v2.h" // Adjust to your actual header path
#include "components/hal.h"    // For the timer initialization

#define LOOP_COUNT 10000000

// --- Shared Global State ---
volatile uint32_t shared_counter = 0;
volatile uint32_t completed_threads = 0;
extern volatile tcb_t *current_thread;
mutex_t my_mutex;

// --- Worker Thread ---
void counting_thread(void) {
    printf("[Thread %u] Starting to count...\n", current_thread->tid);

    for (int i = 0; i < LOOP_COUNT; i++) {
        // CRITICAL SECTION START
        mutex_lock(&my_mutex);
        
        // Read, modify, write (this takes multiple assembly instructions!)
        shared_counter++;
        
        // CRITICAL SECTION END
        mutex_unlock(&my_mutex);
    }

    printf("[Thread %u] Finished counting!\n", current_thread->tid);

    // Safely mark this thread as done
    mutex_lock(&my_mutex);
    completed_threads++;
    mutex_unlock(&my_mutex);

    thread_exit_v2(0);
}

int main(void) {
    printf("========================================\n");
    printf("   Preemptive Mutex Stress Test Start   \n");
    printf("========================================\n\n");

    // 1. Initialize System
    init_allocator();
    scheduler_init();
    mutex_init(&my_mutex);

    // 2. Spawn the competing threads
    create_thread(counting_thread, 1);
    create_thread(counting_thread, 1);

    // 3. Start the Heartbeat (Preemption ON)
    // Assuming you have timer_init() inside hal.c to start the SIGVTALRM
    hardware_timer_init(); 

    // 4. The Idle Loop (Thread 0 waits for workers to finish)
    while (completed_threads < 2) {
        thread_yield(); 
        reap_zombies(); 
    }

    // 5. Turn off the timer so it stops spamming main()
    // Assuming you implemented timer_disable() as discussed earlier
    // timer_disable(); 

    // 6. The Moment of Truth
    printf("\n========================================\n");
    printf("Expected final count : %d\n", LOOP_COUNT * 2);
    printf("Actual final count   : %u\n", shared_counter);
    printf("========================================\n");

    if (shared_counter == (LOOP_COUNT * 2)) {
        printf("SUCCESS: Mutex perfectly protected the shared memory!\n");
    } else {
        printf("FAILURE: Race condition detected. Memory was corrupted.\n");
    }

    return 0;
}