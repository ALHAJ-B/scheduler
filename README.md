# Scheduler (Current Main Branch)

Lightweight user-space cooperative thread scheduler prototype in C.

## Current Project Status (v2)

The active codebase is a **cooperative user-space thread scheduler prototype**. The core implementation resides in `tcb_v2.c` with its public API exposed in `tcb_v2.h`.

Currently, the scheduler operates cooperatively (threads must explicitly yield control), though the foundation for hardware preemption has been laid.

### Implemented Features
* **Memory & State Initialization:** Custom heap allocator and scheduler queue initialization.
* **Thread Management:** Creation of independent threads with distinct, isolated execution stacks.
* **Queueing System:** FIFO `READY` queue management (`enqueue`/`dequeue`) for runnable threads.
* **Context Switching:** Raw assembly-level context switching (`context_switch.S`) to freeze and restore CPU registers.
* **Cooperative Multitasking:** Manual execution hand-off via `thread_yield()`.
* **Lifecycle & Cleanup:** Zombie thread tagging and delayed resource reaping for completed threads.

### Test Entry Points
* **`main.c`:** A "Ping/Pong" scheduler test. Spawns two threads, alternates their execution using a simulated interrupt handler, and reaps them upon completion.
* **`test_v2.c`:** A lightweight yield test demonstrating thread creation and basic cooperative hand-offs via `thread_yield()`.
* **Hardware Abstraction Layer (`hal.c` / `hal.h`):** Provides interrupt enable/disable toggles and a signal-based handler. Currently used to simulate timer interrupts.

### Limitations & Roadmap
This v2 prototype is actively evolving. The following features are **not yet implemented** in the current runnable path:
* True timer-driven preemption (`SIGVTALRM` hardware interrupts).
* Blocking/Waiting primitives (e.g., sleeping, mutexes, condition variables).
* Priority scheduling enforcement (currently strict Round-Robin).
* Production-level synchronization hardening.

> **Note on Legacy Code:** The repository contains older material (`tcb.c` and earlier README revisions) describing a `ucontext`-based design. That documentation serves as historical context but does not reflect the active `v2` raw-assembly code path.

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
