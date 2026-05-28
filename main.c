#include <stdio.h>
#include <stdlib.h>
#include "src/tcb_v2.h" 
#include "components/hal.h"


// --- Worker Function 1 ---
void thread_ping(void) {
    for (int i = 0; i < 3; i++) {
        printf("[Ping] executing step %d...\n", i);
        
        // Voluntarily hand control back to the scheduler
        interrupts_handler(SIGVTALRM); // Simulate a timer interrupt to yield control
    }
    printf("[Ping] finished!\n");
    thread_exit_v2(0);
}

// --- Worker Function 2 ---
void thread_pong(void) {
    for (int i = 0; i < 3; i++) {
        printf("    [Pong] executing step %d...\n", i);
        
        // Voluntarily hand control back to the scheduler
        interrupts_handler(SIGVTALRM); // Simulate a timer interrupt to yield control
    }
    printf("    [Pong] finished!\n");
    thread_exit_v2(0);
}

int main(void) {
    printf("Starting Scheduler Test...\n\n");

    // 1. Initialize your memory allocator and scheduler queues
    init_allocator();
    scheduler_init();

    // 2. Spawn the threads (Assuming priority 1 for both)
    create_thread(thread_ping, 1);
    create_thread(thread_pong, 1);

    // 3. Kick off the scheduler!
    // Since main() is currently executing, yielding here should 
    // freeze main() and wake up the first thread in the READY queue.
    for (int i = 0; i < 10; i++) {
        interrupts_handler(SIGVTALRM);
        reap_zombies(); // Clean up any finished threads
    }

    printf("\nAll threads finished. Scheduler Test Complete!\n");
    return 0;
}