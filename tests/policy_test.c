#include <stdio.h>
#include <stdlib.h>
#include "src/tcb_v2.h"
#include "components/hal.h"

extern tcb_t *current_thread; 

// --- Thread 1: The CPU Hog (Proves Demotion) ---
// This thread does nothing but heavy math. It should burn through its 
// time allotments and plummet to Priority 0.
void cpu_hog_thread(void) {
    printf("[CPU HOG] Started heavy math at Priority %d\n", current_thread->priority);
    
    volatile uint64_t math_counter = 0;
    int last_known_priority = current_thread->priority;

    // Run a massive loop
    for (uint64_t i = 0; i < 800000000; i++) {
        math_counter++;
        
        // If the OS demoted us (or boosted us!), print it out so we can see it happening
        if (current_thread->priority != last_known_priority) {
            if (current_thread->priority < last_known_priority) {
                printf("[CPU HOG] Demoted to Priority %d\n", current_thread->priority);
            } else {
                printf("[CPU HOG] *** GLOBAL BOOST DETECTED! Jumped to Priority %d ***\n", current_thread->priority);
            }
            last_known_priority = current_thread->priority;
        }
    }

    printf("[CPU HOG] Finished math. Exiting.\n");
    thread_exit_v2(0);
}

// --- Thread 2: The Interactive Task (Proves VIP Status) ---
// This thread acts like a keyboard handler. It does a tiny bit of work,
// and then immediately yields. It should NEVER drop below Priority 4.
void interactive_thread(void) {
    printf("[INTERACTIVE] Started at Priority %d\n", current_thread->priority);

    for (int i = 0; i < 15; i++) {
        // Do a tiny bit of "work"
        volatile int fast_math = 0;
        for (int j = 0; j < 5000000; j++) {
            fast_math++;
        }

        printf("[INTERACTIVE] Squeak! I am still at Priority %d\n", current_thread->priority);
        
        // Voluntarily give up the CPU (The MLFQ reward trigger!)
        thread_yield(); 
    }

    printf("[INTERACTIVE] Finished responding. Exiting.\n");
    thread_exit_v2(0);
}

int main(void) {
    printf("========================================\n");
    printf(" MLFQ Scheduler Benchmark Start \n");
    printf("========================================\n\n");

    init_allocator();
    scheduler_init();

    // Spawn our two competitors
    tcb_t *hog_tcb = create_thread(cpu_hog_thread, 4);
    tcb_t *mouse_tcb = create_thread(interactive_thread, 4);

    // Fire up the preemptive hardware timer
    hardware_timer_init();

    // Main thread goes to sleep and waits for them to finish
    thread_join(mouse_tcb->tid);
    thread_join(hog_tcb->tid);

    printf("\n========================================\n");
    printf("SUCCESS: Scheduler survived the benchmark!\n");
    printf("========================================\n");

    return 0;
}