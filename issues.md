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

## Runtime Behavior (Run 1)

The compiled binary was executed with the `churn` argument (`./kernal_test churn`) to trigger the Memory Churn Test scenario present in the code.

### Output and Errors

```text
--- Running Memory Churn Test ---
Spawning 10,000 threads to check for memory leaks...
Error: Thread 8673 tried to unlock a mutex it doesn't own
```

### Observation

After spawning several thousands of threads (up to 8673), the program threw an error related to a thread attempting to unlock an unowned mutex. The test did not complete, and the execution hung or blocked following the error message without returning to the shell prompt, suggesting a deadlock or a fatal failure in the scheduler/concurrency logic.

## Runtime Behavior (Run 2)

Tests were run again after apparent underlying code or branch changes (switched to `main` branch). The `kernal_test churn` command was executed again.

### Output and Errors

```text
--- Running Memory Churn Test ---
Spawning 100000 threads to check for memory leaks...
SUCCESS: 100,000 threads created, joined, and reaped safely.
```

### Observation

The updated code now creates 100,000 threads successfully instead of 10,000 and the previous mutex unlocking error no longer reproduces. The threads were safely created, joined, and reaped, and the process cleanly exited to the shell prompt. The issue appears to have been resolved in the current codebase state.

## IPC Test (`./kernal_test ipc`)

### Output and Errors

```text
--- Running IPC Mailbox Stress Test ---
[Sender] Sent 0 messages...
[Sender] Sent 100 messages...
[Sender] Sent 200 messages...
[Sender] Sent 300 messages...
[Sender] Sent 400 messages...
[Sender] Sent 500 messages...
[Sender] Sent 600 messages...
[Sender] Sent 700 messages...
[Sender] Sent 800 messages...
[Sender] Sent 900 messages...
[Receiver] Successfully verified 1000 messages.
```

### Observation

The IPC Mailbox Stress test succeeds easily, passing messages effectively between a sender (up to 900+ logged) and a receiver which successfully verified all 1,000 messages. 

## Chaos Test (`./kernal_test chaos`)

### Output and Errors

```text
--- INITIALIZING CHAOS MODE ---
All chaos threads spawned. Waiting for join...
[Sender] Sent 0 messages...
[Sender] Sent 100 messages...
[Sender] Sent 200 messages...
[CPU HOG] Started heavy math at Priority 4
[INTERACTIVE] Started at Priority 4
[INTERACTIVE] Squeak! I am still at Priority 4
[Sender] Sent 300 messages...
[Sender] Sent 400 messages...
[Sender] Sent 500 messages...
[INTERACTIVE] Squeak! I am still at Priority 4
[Sender] Sent 600 messages...
[Sender] Sent 700 messages...
[INTERACTIVE] Squeak! I am still at Priority 4
[Sender] Sent 800 messages...
[Sender] Sent 900 messages...
[Receiver] Successfully verified 1000 messages.
[INTERACTIVE] Squeak! I am still at Priority 4
[INTERACTIVE] Squeak! I am still at Priority 4
[INTERACTIVE] Squeak! I am still at Priority 4
[INTERACTIVE] Squeak! I am still at Priority 4
[INTERACTIVE] Squeak! I am still at Priority 4
[CPU HOG] Demoted to Priority 3
[INTERACTIVE] Squeak! I am still at Priority 3
[INTERACTIVE] Squeak! I am still at Priority 3
[INTERACTIVE] Squeak! I am still at Priority 3
[INTERACTIVE] Squeak! I am still at Priority 3
[INTERACTIVE] Squeak! I am still at Priority 3
[INTERACTIVE] Squeak! I am still at Priority 3
[INTERACTIVE] Squeak! I am still at Priority 3
[INTERACTIVE] Finished responding. Exiting.
[CPU HOG] Demoted to Priority 2
[CPU HOG] Demoted to Priority 1
[CPU HOG] Demoted to Priority 0
[CPU HOG] Finished math. Exiting.

[CHAOS] KERNEL STABLE. ALL SYSTEMS NOMINAL.
```

### Observation

The Chaos test successfully mixed MLFQ priority demotions (`CPU HOG`), successful IPC transmission (`Sender` and `Receiver`), and interactive thread yields out-of-order without deadlocks or crashes. The `CPU HOG` thread was properly demoted from Priority 4 down to 0 during its execution, and the kernel exited clean and stable (`KERNEL STABLE. ALL SYSTEMS NOMINAL.`). The scheduler proves robust under load.
