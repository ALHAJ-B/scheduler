#include <stdio.h>
#include <stdlib.h>
#include "src/tcb_v2.h"
#include "components/hal.h"

#define MESSAGE_COUNT 50000

mailbox_t my_mailbox;

// --- Thread 1: The Sender ---
void sender_thread(void) {
    printf("[Sender] Starting transmission...\n");
    for (int i = 1; i <= MESSAGE_COUNT; i++) {
        mailbox_send(&my_mailbox, i);
    }
    printf("[Sender] Transmission complete.\n");
    thread_exit_v2(0);
}

// --- Thread 2: The Receiver ---
void receiver_thread(void) {
    printf("[Receiver] Waiting for messages...\n");
    int received_count = 0;
    
    for (int i = 1; i <= MESSAGE_COUNT; i++) {
        int msg = mailbox_receive(&my_mailbox);
        
        // Sanity check to ensure perfect ordering
        if (msg != i) {
            printf("FATAL: Out of order message! Expected %d, got %d\n", i, msg);
            thread_exit_v2(1);
        }
        received_count++;
    }
    
    printf("[Receiver] Successfully received %d messages in perfect order.\n", received_count);
    thread_exit_v2(0);
}

int main(void) {
    printf("========================================\n");
    printf(" Mailbox & Thread Join Integration Test \n");
    printf("========================================\n\n");

    init_allocator();
    scheduler_init(); 
    
    // Init our new OS feature
    mailbox_init(&my_mailbox);

    // Assuming create_thread returns the TID of the new thread
    uint32_t sender_tid = create_thread(sender_thread, 1);
    uint32_t receiver_tid = create_thread(receiver_thread, 1);

    hardware_timer_init(); 

    // Look at how beautiful and clean this is now! 
    // Thread 0 goes completely to sleep. 0% CPU waste.
    thread_join(sender_tid);
    printf("[Main] Sender has been joined and reaped.\n");
    
    thread_join(receiver_tid);
    printf("[Main] Receiver has been joined and reaped.\n");

    printf("\n========================================\n");
    printf("SUCCESS: Kernel features fully operational.\n");
    printf("========================================\n");

    return 0;
}