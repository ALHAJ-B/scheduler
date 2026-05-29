#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include "src/tcb_v2.h"
#include "components/hal.h"

#define TOTAL_PIZZAS 100000

// --- Shared State ---
mutex_t kitchen_mutex;
cond_t pizza_ready;
cond_t counter_empty;

volatile int pizza_on_counter = 0; // 0 = empty, 1 = full
volatile int pizzas_eaten = 0;
volatile int completed_threads = 0;

// --- Thread 1: The Producer (Chef) ---
void chef_thread(void) {
    printf("[Chef] Starting shift...\n");

    for (int i = 0; i < TOTAL_PIZZAS; i++) {
        mutex_lock(&kitchen_mutex);

        // If the counter is full, wait for the customer to eat!
        while (pizza_on_counter == 1) {
            cond_wait(&counter_empty, &kitchen_mutex);
        }

        // Make the pizza
        pizza_on_counter = 1;

        // Ring the bell to wake up the customer
        cond_signal(&pizza_ready);

        mutex_unlock(&kitchen_mutex);
    }

    printf("[Chef] Shift over! Made %d pizzas.\n", TOTAL_PIZZAS);
    
    mutex_lock(&kitchen_mutex);
    completed_threads++;
    mutex_unlock(&kitchen_mutex);
    
    thread_exit_v2(0);
}

// --- Thread 2: The Consumer (Customer) ---
void customer_thread(void) {
    printf("[Customer] Ready to eat...\n");

    for (int i = 0; i < TOTAL_PIZZAS; i++) {
        mutex_lock(&kitchen_mutex);

        // If there is no pizza, wait in the chair!
        while (pizza_on_counter == 0) {
            cond_wait(&pizza_ready, &kitchen_mutex);
        }

        // Eat the pizza
        pizza_on_counter = 0;
        pizzas_eaten++;

        // Tell the chef the counter is empty
        cond_signal(&counter_empty);

        mutex_unlock(&kitchen_mutex);
    }

    printf("[Customer] Full! Eaten %d pizzas.\n", pizzas_eaten);
    
    mutex_lock(&kitchen_mutex);
    completed_threads++;
    mutex_unlock(&kitchen_mutex);
    
    thread_exit_v2(0);
}

int main(void) {
    printf("========================================\n");
    printf(" Producer/Consumer Stress Test Start \n");
    printf("========================================\n\n");

    init_allocator();
    scheduler_init();
    
    mutex_init(&kitchen_mutex);
    cond_init(&pizza_ready);
    cond_init(&counter_empty);

    // Spawn the threads
    create_thread(chef_thread, 1);
    create_thread(customer_thread, 1);

    // Turn on preemption
    hardware_timer_init(); 

    // Wait for them to finish
    while (completed_threads < 2) {
        thread_yield(); 
        reap_zombies(); 
    }

    printf("\n========================================\n");
    printf("Expected pizzas eaten : %d\n", TOTAL_PIZZAS);
    printf("Actual pizzas eaten   : %d\n", pizzas_eaten);
    printf("========================================\n");

    if (pizzas_eaten == TOTAL_PIZZAS) {
        printf("SUCCESS: Condition Variables handled the handoff perfectly!\n");
    } else {
        printf("FAILURE: Threads lost synchronization.\n");
    }

    return 0;
}