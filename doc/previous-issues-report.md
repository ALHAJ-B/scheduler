# Previous Issues Report

This document summarizes the main issues encountered while validating and hardening the current scheduler prototype, along with their root causes and fixes.

## 1. Build System Drift

### Symptom
- `make clean && make` failed with errors such as:
  - `No rule to make target 'src/tcb.h'`
  - duplicate symbol linker errors for allocator and HAL functions

### Root Cause
- The `Makefile` still referenced older v1-era dependencies and object files.
- Some source files were being compiled and also included directly, which caused duplicate definitions at link time.

### Fix
- Updated the `Makefile` to match the active v2 source layout.
- Removed stale dependencies and duplicate object links.
- Kept the direct `gcc` build path working as the most reliable verified build method.

## 2. HAL / Interrupt Logging Noise

### Symptom
- Runs often printed only repeated `Interrupts disabled` / `Interrupts enabled` messages.
- This drowned out the actual scheduler behavior.

### Root Cause
- `interrupts_enable()` and `interrupts_disable()` printed on every call.
- Those functions are used very frequently in queue and mutex code.

### Fix
- Removed the debug prints from the interrupt mask helpers.
- Kept the masking behavior, but eliminated the output spam.

## 3. Signal Handling and Timer Mismatch

### Symptom
- Timer behavior was inconsistent and sometimes the scheduler did not preempt as expected.

### Root Cause
- The signal handler path and the timer source were not aligned cleanly.
- `SIGVTALRM` was the intended interrupt source, but the setup path was inconsistent.

### Fix
- Configured `hardware_timer_init()` to install the `SIGVTALRM` handler.
- Switched the timer to `ITIMER_VIRTUAL` so the signal source matched the handler path.
- Removed `SA_NODEFER` to avoid nested signal reentry.

## 4. Zombie Cleanup and Context Safety

### Symptom
- Under heavier workloads, the scheduler could segfault, stall, or appear to lose a thread.
- Higher loop counts made the problem more visible.

### Root Cause
- Zombie reaping could happen too early, before the current thread had safely switched away.
- That created a use-after-free style failure mode when a running thread was reclaimed too soon.

### Failure Chain Note
I pulled the exact scheduler paths that caused the crash so the failure chain could be explained clearly, not just described as symptoms.

### Fix
- Moved zombie reaping so it happens after the context switch returns.
- Ensured cleanup no longer frees the currently executing thread prematurely.

## 5. Interrupt-State Restoration Bugs

### Symptom
- Some execution paths could leave interrupts disabled.
- That could stall the scheduler or make progress appear random.

### Root Cause
- Several early-return paths in scheduler and mutex code did not always restore interrupt state.

### Fix
- Added interrupt restoration before early returns in:
  - `thread_yield()`
  - `create_thread()` error paths
  - `mutex_lock()` null/current-thread guard
  - `mutex_unlock()` null/current-thread guard
  - `thread_sleep()` null/current-thread guard

## 6. High-Load Stress Failure

### Symptom
- The mutex stress test behaved normally at lower iteration counts, but higher counts occasionally caused stalls or segfaults.

### Root Cause
- The combination of noisy interrupt handling, premature cleanup, and fragile interrupt-state management only showed up reliably under longer runs.

### Fix
- After the scheduler cleanup above, the stress test ran correctly at both:
  - 1,000,000 iterations
  - 10,000,000 iterations

## 7. Assembly Stack Warning

### Symptom
- The linker warned about a missing `.note.GNU-stack` section in `context_switch.S`.

### Root Cause
- The assembly file did not declare a non-executable stack section.

### Fix
- Added the standard GNU stack note section:

```asm
.section .note.GNU-stack,"",@progbits
```

## Verified Current State

The following current entry points were validated after the fixes:
- `main.c` Ping/Pong scheduler test
- `mutex_test.c` mutex stress test

Both now complete successfully with the current codebase.

## Summary

The main issues were not a single bug, but a combination of:
- stale build wiring
- noisy debug output
- signal/timer inconsistency
- premature zombie cleanup
- interrupt-state restoration gaps

The scheduler is now in a much more stable state, and the README has been updated to reflect the active v2 code path.
