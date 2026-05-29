#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "src/tcb_v2.h"
#include "components/hal.h"
// #include "policy_test.c"

extern tcb_t *current_thread;

// ==========================================
// TEST 1: Thread Lifecycle & Memory Churn
// ==========================================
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

void short_lived_thread(void) {
    // Do absolutely nothing and immediately die.
    thread_exit_v2(0);
}

void run_churn_test(void) {
    printf("--- Running Memory Churn Test ---\n");
    printf("Spawning 100000 threads to check for memory leaks...\n");

    for (int i = 0; i < 100000; i++) {
        tcb_t *t = create_thread(short_lived_thread, 4);
        if (t == NULL) {
            printf("FATAL: Allocator failed at thread %d!\n", i);
            exit(1);
        }
        thread_join(t->tid);
    }

    printf("SUCCESS: 100,000 threads created, joined, and reaped safely.\n");
}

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

// ==========================================
// PLACEHOLDERS FOR UPCOMING TESTS
// ==========================================
void run_preemption_test(void) { printf("Preemption test not implemented yet.\n"); }
void run_mlfq_test(void)       { printf("MLFQ test not implemented yet.\n"); }
void run_sleep_test(void)      { printf("Sleep precision test not implemented yet.\n"); }
void run_sync_test(void)       { printf("Mutex/Cond test not implemented yet.\n"); }
// void run_ipc_test(void)        { printf("Mailbox IPC test not implemented yet.\n"); }
// void run_chaos_test(void)      { printf("Chaos test not implemented yet.\n"); }

// ==========================================
// THE OS BOOTLOADER & TEST ROUTER
// ==========================================
int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf("Usage: ./kernel_test [churn|preemption|mlfq|sleep|sync|ipc|chaos]\n");
        return 1;
    }

    // 1. Boot the OS Subsystems
    init_allocator();
    scheduler_init();
    hardware_timer_init(); // Start the preemption engine

    // 2. Route to the requested benchmark
    if (strcmp(argv[1], "churn") == 0) {
        run_churn_test();
    } else if (strcmp(argv[1], "preemption") == 0) {
        run_preemption_test();
    } else if (strcmp(argv[1], "mlfq") == 0) {
        run_mlfq_test();
    } else if (strcmp(argv[1], "sleep") == 0) {
        run_sleep_test();
    } else if (strcmp(argv[1], "sync") == 0) {
        run_sync_test();
    } else if (strcmp(argv[1], "ipc") == 0) {
        run_ipc_test();
    } else if (strcmp(argv[1], "chaos") == 0) {
        run_chaos_test();
    } else {
        printf("Unknown test: %s\n", argv[1]);
        return 1;
    }

    return 0;
}