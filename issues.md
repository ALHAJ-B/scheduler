# `kernal_test.c` Execution Report

## Compilation

The program was compiled with the following user-provided command:

```bash
gcc -Wall -g -o kernal_test kernal_test.c src/tcb_v2.c components/hal.c context_switch.S
```

### Compilation Warnings
The compilation succeeded, but a warning was produced:

```
src/tcb_v2.c: In function ‘thread_yield’:
src/tcb_v2.c:243:26: warning: initialization discards ‘volatile’ qualifier from pointer target type [-Wdiscarded-qualifiers]
  243 |     tcb_t *prev_thread = current_thread;
      |                          ^~~~~~~~~~~~~~
```

## Runtime Behavior

The compiled binary was executed with the `churn` argument (`./kernal_test churn`) to trigger the Memory Churn Test scenario present in the code.

### Output and Errors

```text
--- Running Memory Churn Test ---
Spawning 10,000 threads to check for memory leaks...
Error: Thread 8673 tried to unlock a mutex it doesn't own
```

### Observation

After spawning several thousands of threads (up to 8673), the program threw an error related to a thread attempting to unlock an unowned mutex. The test did not complete, and the execution hung or blocked following the error message without returning to the shell prompt, suggesting a deadlock or a fatal failure in the scheduler/concurrency logic.
