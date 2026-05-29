// #include <stdio.h>
// #include <stdlib.h>
// #include "src/tcb_v2.h"
// #include "components/hal.h"

// #define MESSAGE_COUNT 50000

// mailbox_t my_mailbox;

// // --- Thread 1: The Sender ---
// void sender_thread(void) {
//     printf("[Sender] Starting transmission...\n");
//     for (int i = 1; i <= MESSAGE_COUNT; i++) {
//         mailbox_send(&my_mailbox, i);
//     }
//     printf("[Sender] Transmission complete.\n");
//     thread_exit_v2(0);
// }

// // --- Thread 2: The Receiver ---
// void receiver_thread(void) {
//     printf("[Receiver] Waiting for messages...\n");
//     int received_count = 0;
    
//     for (int i = 1; i <= MESSAGE_COUNT; i++) {
//         int msg = mailbox_receive(&my_mailbox);
        
//         // Sanity check to ensure perfect ordering
//         if (msg != i) {
//             printf("FATAL: Out of order message! Expected %d, got %d\n", i, msg);
//             thread_exit_v2(1);
//         }
//         received_count++;
//     }
    
//     printf("[Receiver] Successfully received %d messages in perfect order.\n", received_count);
//     thread_exit_v2(0);
// }

// int main(void) {
//     printf("========================================\n");
//     printf(" Mailbox & Thread Join Integration Test \n");
//     printf("========================================\n\n");

//     init_allocator();
//     scheduler_init(); 
    
//     // Init our new OS feature
//     mailbox_init(&my_mailbox);

//     // Assuming create_thread returns the TID of the new thread
//     uint32_t sender_tid = create_thread(sender_thread, 1);
//     uint32_t receiver_tid = create_thread(receiver_thread, 1);

//     hardware_timer_init(); 

//     // Look at how beautiful and clean this is now! 
//     // Thread 0 goes completely to sleep. 0% CPU waste.
//     thread_join(sender_tid);
//     printf("[Main] Sender has been joined and reaped.\n");
    
//     thread_join(receiver_tid);
//     printf("[Main] Receiver has been joined and reaped.\n");

//     printf("\n========================================\n");
//     printf("SUCCESS: Kernel features fully operational.\n");
//     printf("========================================\n");

//     return 0;
// }



// ==========================================
// TEST 6: Mailbox IPC Stress Test
// ==========================================
#define IPC_MSG_COUNT 1000
mailbox_t stress_box;

void ipc_sender(void) {
    for (int i = 0; i < IPC_MSG_COUNT; i++) {
        mailbox_send(&stress_box, i);
        if (i % 100 == 0) printf("[Sender] Sent %d messages...\n", i);
    }
    thread_exit_v2(0);
}

void ipc_receiver(void) {
    int expected = 0;
    while (expected < IPC_MSG_COUNT) {
        int val = mailbox_receive(&stress_box);
        if (val != expected) {
            // This would happen if your Ring Buffer logic is broken!
            printf("FATAL IPC ERROR: Expected %d, got %d\n", expected, val);
            exit(1);
        }
        expected++;
    }
    printf("[Receiver] Successfully verified %d messages.\n", expected);
    thread_exit_v2(0);
}

void run_ipc_test(void) {
    printf("--- Running IPC Mailbox Stress Test ---\n");
    mailbox_init(&stress_box);
    
    tcb_t *s = create_thread(ipc_sender, 4);
    tcb_t *r = create_thread(ipc_receiver, 4);
    
    thread_join(s->tid);
    thread_join(r->tid);
}

// ==========================================
// TEST 7: THE CHAOS TEST (The Final Boss)
// ==========================================
void run_chaos_test(void) {
    printf("--- INITIALIZING CHAOS MODE ---\n");
    
    // 1. Start an IPC pair (Testing Sync/Mailboxes)
    mailbox_init(&stress_box);
    tcb_t *s = create_thread(ipc_sender, 4);
    tcb_t *r = create_thread(ipc_receiver, 4);

    // 2. Start a CPU Hog (Testing MLFQ Demotion)
    tcb_t *hog = create_thread(cpu_hog_thread, 4); // Use the function from earlier

    // 3. Start a high-priority "Ticker" (Testing Preemption)
    tcb_t *ticker = create_thread(interactive_thread, 4);

    printf("All chaos threads spawned. Waiting for join...\n");

    thread_join(s->tid);
    thread_join(r->tid);
    thread_join(hog->tid);
    thread_join(ticker->tid);

    printf("\n[CHAOS] KERNEL STABLE. ALL SYSTEMS NOMINAL.\n");
}