# Scheduler (Current Main Branch)

Lightweight user-space cooperative thread scheduler prototype in C.

## Current Status

The current main branch is functional with the test harness in `main.c`.

Verified build and run commands:

Using Makefile:

```bash
make clean
make
./scheduler
```

Using direct gcc:

```bash
gcc -Wall -g -o scheduler_test main.c src/tcb_v2.c context_switch.S
./scheduler_test
```

Observed runtime behavior:
- Two worker threads (`Ping` and `Pong`) alternate execution.
- Threads voluntarily yield using `thread_yield()`.
- Threads exit cleanly with `thread_exit_v2()`.
- Zombie threads are reaped via `reap_zombies()`.
- Program reaches completion message without crash.

## What This Version Can Do

- Initialize allocator and scheduler state (`init_allocator`, `scheduler_init`).
- Create threads with dedicated stacks (`create_thread`).
- Perform context switching via assembly trampoline (`switch_context` in `context_switch.S`).
- Cooperative scheduling using explicit yields (`thread_yield`).
- Track and clean up finished threads (`thread_exit_v2`, `reap_zombies`).

## What This Version Is Not Yet

- Not preemptive yet (no timer-driven forced context switch).
- No blocking/wait primitives implemented for real synchronization workflows.
- No priority-aware policy enforcement beyond storing priority in TCB.
- No production hardening yet (signal-safety, robust teardown, stress coverage).

## Core Files

- `main.c`: current functional test driver.
- `src/tcb_v2.c`: scheduler/thread lifecycle implementation.
- `src/tcb_v2.h`: TCB and scheduler interface.
- `context_switch.S`: low-level register/context switching.
- `cpu_context.h`: CPU context layout.

## Notes

- Linker may show a GNU stack warning for `context_switch.S`:
  - `missing .note.GNU-stack section implies executable stack`
- This warning does not prevent current execution, but should be fixed before release by adding the proper `.note.GNU-stack` section in assembly.

## Quick Wrap Checklist

Before tagging a wrap-up milestone:
1. Add minimal automated run test (build + expected output check).
2. Document intended next step (preemption path and target timeline).
3. Fix GNU stack note in assembly for cleaner toolchain output.
4. Freeze interfaces in `src/tcb_v2.h` for downstream users.
