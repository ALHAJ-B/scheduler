# Preemptive Thread Scheduler

A fully functional preemptive thread scheduler using POSIX signals and ucontext.

## Architecture

### Core Components

1. **Timer-Based Preemption** (`setup_timer()`)
   - Uses `setitimer()` to fire `SIGALRM` every 10ms
   - Signal handler automatically switches to scheduler on interrupt
   - Enables true preemption, not just cooperative multitasking

2. **Context Switching** (`ucontext` API)
   - Uses `getcontext()`, `makecontext()`, `setcontext()`, and `swapcontext()`
   - Each thread gets its own 8KB stack
   - Scheduler runs in its own context for clean separation

3. **Round-Robin Scheduling**
   - `scheduler()` selects next READY thread
   - Threads rotate in circular fashion
   - `thread_yield()` voluntarily yields execution
   - Timer interrupts force preemption every 10ms

4. **Mutex Synchronization**
   - `mutex_lock()` / `mutex_unlock()` for critical sections
   - Uses POSIX pthread mutexes for simplicity
   - Protects shared resources (like stdout)

## Key Functions

### Thread Management
- `thread_create(func)` - Create and queue a new thread
- `thread_yield()` - Voluntarily yield to scheduler
- `thread_exit()` - Terminate current thread

### Synchronization
- `mutex_init(m)` - Initialize a mutex
- `mutex_lock(m)` - Acquire lock
- `mutex_unlock(m)` - Release lock
- `mutex_destroy(m)` - Clean up mutex

### System Setup
- `setup_timer()` - Configure 10ms timer interrupt
- `init_main_thread()` - Initialize scheduler context
- `start_scheduler()` - Begin thread execution

## How It Works

1. **Initialization Phase**
   ```
   init_main_thread() 
   → thread_create(thread1_func)
   → thread_create(thread2_func)
   → setup_timer()
   → start_scheduler()
   ```

2. **Execution Phase**
   ```
   Thread1 runs → (after 10ms) Timer fires → SIGALRM → Scheduler
   Scheduler saves Thread1 context → Switches to Thread2
   Thread2 runs → (after 10ms) Timer fires → SIGALRM → Scheduler
   Scheduler saves Thread2 context → Switches to Thread1
   ... (repeats until threads exit)
   ```

3. **Preemption Flow**
   ```
   [Thread Running] 
           ↓
   [10ms Timer expires]
           ↓
   [SIGALRM Signal]
           ↓
   [signal_handler() called]
           ↓
   [swapcontext() → scheduler_context]
           ↓
   [scheduler_loop() runs]
           ↓
   [Select next ready thread]
           ↓
   [setcontext() → next thread]
   ```

## Building & Running

```bash
# Build with Makefile
make

# Run scheduler
./scheduler

# Clean build
make clean
```

## Expected Output

When you run the program, you should see alternating Ping/Pong messages:
```
Starting scheduler with 2 threads...
Timer will preempt threads every 10ms

Ping
Pong
Ping
Pong
Ping
Pong
...
All threads completed!
```

The alternating pattern shows that:
- Timer interrupts are working correctly
- Context switching is successful
- Both threads are executing
- Scheduler is doing fair round-robin scheduling

## Technical Details

### Memory Layout
- Main Thread: 8KB stack for scheduler_loop()
- Thread 1: 8KB stack for thread1_func()
- Thread 2: 8KB stack for thread2_func()
- TCB Array: up to 128 thread control blocks

### Signal Handling
- Signal handler uses `swapcontext()` (signal-safe)
- Preserves both old and new context automatically
- No manual stack manipulation needed

### Thread States
- `READY`: Thread can be executed
- `RUNNING`: Currently executing
- `BLOCKED`: Waiting on resource (unused in this scheduler)
- `TERMINATED`: Thread has exited

## Limitations

- Fixed 8KB stack per thread (adjust STACK_SIZE if needed)
- Maximum 128 threads (adjust MAX_THREADS if needed)
- No I/O blocking support
- Simple round-robin scheduling (no priority)
- No thread-local storage

## Future Enhancements

- Priority-based scheduling
- Dynamic thread stack sizing
- Condition variables for advanced synchronization
- Thread cancellation and cleanup
- Per-thread errno handling
- Stack overflow detection
