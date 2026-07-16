# Scheduler

A small C thread-scheduler prototype that currently runs as a cooperative user-space scheduler with a raw-assembly context switch path and an experimental timer-based preemption layer.

## Current Status

The active implementation lives in `src/tcb_v2.c` and is described by `src/tcb_v2.h`.

The current codebase can:
- initialize the custom heap allocator used by the scheduler
- create threads with isolated stacks
- enqueue and dequeue runnable threads with a FIFO ready queue
- switch execution using the assembly routine in `context_switch.S`
- cooperatively hand off execution with `thread_yield()`
- mark finished threads as zombies and free them later
- run a mutex stress test with preemption enabled through `components/hal.c`

The codebase is still evolving, so there are a few limitations and rough edges documented below.

## What Is Implemented

### Memory and Scheduler State
- `init_allocator()` creates and installs the global heap state.
- `scheduler_init()` creates the main thread record and initializes the ready, waiting, and sleeping queues.
- Thread control blocks are stored in `thread_registry`.

### Thread Creation and Lifecycle
- `create_thread()` allocates a `tcb_t`, allocates a private stack, and initializes the CPU context for the target architecture.
- `thread_exit_v2()` marks the current thread as `ZOMBIE`, records an exit code, and yields control.
- `reap_zombies()` frees completed thread stacks and thread records after they are no longer running.

### Scheduling
- `enqueue()` and `dequeue()` provide FIFO queue management for runnable threads.
- `thread_yield()` performs cooperative scheduling by switching to the next ready thread.
- `thread_sleep()` moves the current thread to the sleeping queue until its wake-up tick is reached.
- `wake_sleeping_threads()` moves expired sleeping threads back to the ready queue.

### Synchronization
- `mutex_init()`, `mutex_lock()`, and `mutex_unlock()` provide a simple mutex wrapper with a waiting queue.
- The mutex implementation is integrated with the scheduler queues so blocked threads can be resumed later.

### Preemption Support
- `components/hal.c` installs a `SIGVTALRM` handler and timer setup using `setitimer()`.
- `interrupts_disable()` and `interrupts_enable()` block and unblock the timer signal.
- `interrupts_handler()` increments the tick counter, wakes sleeping threads, and yields when the timer fires.

## Test Entry Points

### `main.c`
A Ping/Pong scheduler demo.
- initializes the allocator and scheduler
- creates two worker threads
- alternates execution through simulated timer interrupts
- reaps the worker threads when they exit

### `mutex_test.c`
A stress test for the mutex and scheduling path.
- creates two worker threads that repeatedly increment a shared counter
- uses a mutex to protect the critical section
- starts the timer handler path through `hardware_timer_init()`
- checks that the final counter value matches the expected total

### `src/test_v2.c`
A lightweight cooperative test.
- creates two threads
- yields manually between them
- demonstrates the basic v2 scheduling API

## Build and Run

The direct compile path is the most reliable verified command for the current tree:

```bash
gcc -Wall -Wextra -g -I../os_programs -Isrc -o scheduler_test main.c src/tcb_v2.c components/hal.c context_switch.S
./scheduler_test
```

For the mutex stress test:

```bash
gcc -Wall -Wextra -g -I../os_programs -Isrc -o mutex_test tests/mutex_test.c src/tcb_v2.c components/hal.c context_switch.S
./mutex_test
```

If your local `Makefile` is in sync with the current v2 layout, it should build the same object set. If it still references older headers or object files, update it to match the current source tree before relying on it.

## Expected Runtime Behavior

### Scheduler Demo
You should see alternating Ping/Pong output, thread exit messages, zombie reaping, and a final completion message.

### Mutex Stress Test
You should see both worker threads start, complete their counters, and report:
- the expected final count
- the actual final count
- a success message when the mutex protects the shared counter correctly

## Current Architecture

```mermaid
flowchart TD
    A[main.c or mutex_test.c] --> B[init_allocator()]
    B --> C[scheduler_init()]
    C --> D[create_thread()]
    D --> E[ready_queue]
    E --> F[thread_yield()]
    F --> G[switch_context()]
    G --> H[worker thread]
    H --> I[thread_exit_v2()]
    I --> J[reap_zombies()]
    K[hardware_timer_init()] --> L[SIGVTALRM handler]
    L --> F
```

## Important Files

- `src/tcb_v2.c`: thread lifecycle, queues, mutexes, sleeping, zombie cleanup
- `src/tcb_v2.h`: public v2 scheduler API and types
- `components/hal.c`: timer signal setup and interrupt masking helpers
- `components/hal.h`: HAL declarations
- `context_switch.S`: architecture-specific context switch assembly
- `cpu_context.h`: CPU register layout used by the context switch
- `main.c`: Ping/Pong demo
- `mutex_test.c`: mutex stress test
- `src/test_v2.c`: small cooperative yield test
- `src/depreciated/tcb.c`: older ucontext-based implementation kept as reference
- `src/tcb_v2_compat.c`: compatibility layer for the older v1-style API

## Known Limitations

- The scheduler is still largely cooperative in practice even though the timer path exists.
- Preemption support is experimental and still sensitive to signal masking and critical-section handling.
- Blocking primitives like condition variables are not implemented.
- Priority scheduling is stored in the TCB, but the current policy is effectively round-robin/FIFO.
- The project still includes some historical and compatibility code paths that are not the primary execution path.

## Notes on the Assembly Path

`context_switch.S` is responsible for saving and restoring CPU context.

When building assembly objects, make sure the file includes the GNU stack note section so the linker does not warn about an executable stack:

```asm
.section .note.GNU-stack,"",@progbits
```

## Suggested Next Steps

1. Factor the scheduler into cleaner modules so the allocator, queueing, and timer paths are separated.
2. Add a small automated regression test for the Ping/Pong demo and the mutex stress test.
3. Tighten interrupt masking and the preemption path so timer-driven scheduling is fully deterministic.
4. Remove or quarantine the historical compatibility layer once the v2 API is the only supported path.
