# Ember OS — A Simple OS From Scratch (Design & Learning Roadmap)

> Working name: **Ember**.
> Status: Design draft v0.2 — focused, beginner-first.
> Goal: **learn all the core OS fundamentals by hand-building a simple monolithic OS**
> on real hardware (ESP32-C3, RISC-V), with **no pre-built OS/RTOS/HAL**.
> On execution this is saved to `docs/DESIGN.md` and `docs/ROADMAP.md`.

---

## Context

The purpose of this project is **learning**, not shipping a product. We build a small,
legible operating system from scratch on hardware the author owns — the **ESP32-C3**
(32-bit RISC-V, `RV32IMC`, single core @160 MHz, 400 KB SRAM, ~4 MB SPI flash, **no
MMU**). The whole point is to understand *how an OS works* by writing every layer
ourselves and watching it run on real silicon.

This is intentionally a **simple monolithic OS** (everything in one address space, one
privilege level). Advanced topics — memory protection, capabilities, microkernel
isolation, networking, cloud, AI — are **explicitly out of scope** and deferred to a
possible *second* project (see §13). Keeping scope tight is what makes the
fundamentals learnable.

### What "from scratch / no external toolchains" means here
We build **everything that is the OS** ourselves. We depend on exactly the minimum
that cannot be the OS project itself:

| We build by hand | We do **not** build (and why) |
|---|---|
| Boot code, startup, linker script | The **C compiler/assembler/linker** (upstream `riscv32` GCC or LLVM) — writing a compiler is a different lifetime project, not an OS one. |
| All drivers (UART, GPIO, timer) from the TRM | The **silicon mask-ROM bootloader** — burned into the chip, physically unremovable. |
| Scheduler, context switch, sync primitives | A **flashing transport** (esptool serial or OpenOCD/JTAG) — just moves bytes into flash; not part of the OS. |
| Our own minimal `printf`, string/mem helpers | `libgcc` compiler intrinsics (e.g. 32-bit divide) — these belong to the compiler. |

**No ESP-IDF, no FreeRTOS, no vendor HAL, no third-party libc, no pre-built RTOS.**
Every line of "the OS" is ours and explainable.

### Assumptions
1. **Target:** ESP32-C3 only. (No multi-core, no MMU concerns.)
2. **Language:** C + RISC-V assembly. Maximum legibility, zero hidden runtime.
3. **Style:** simple monolithic OS / educational RTOS. Determinism and clarity over
   features.
4. **Success = understanding.** A milestone "counts" when you can explain *why* it
   works, not just that it blinks.

---

## 0. How We Work (learning method)

This is a **build-first** project. We do **not** re-document OS theory that is already
well covered online (OSDev wiki, OSTEP, the RISC-V spec, countless tutorials). Instead:

- We **implement milestone by milestone** (§12), writing real code that runs on the
  C3.
- At each step, the **OS concept is explained inline, in context, attached to the code
  we're writing** — e.g. when we write the context-switch assembly, that's when we
  explain what a context switch is, why we save those exact registers, and how it
  "virtualizes the CPU." Theory arrives exactly when you need it.
- This doc stays a **lean roadmap + decision record**, not a textbook. Explanations
  live in code comments and in the conversation as we build, plus brief per-milestone
  concept notes in `docs/notes/Mx-*.md` when something deserves a permanent write-up.
- **Definition of done for a milestone:** it runs on hardware (or QEMU) **and** you can
  explain *why* it works, not just that it does.

So this file answers "what are we building and in what order, and why these
decisions." The *learning* happens in the implementation.

---

## 1. Goals, Non-Goals, Principles

### Goals
- Understand, by building: **boot, hardware access, interrupts, context switching,
  scheduling, synchronization, and basic memory management.**
- A working **preemptive multitasking** kernel on real hardware.
- Code that is **small and readable** — you can hold the whole system in your head.

### Non-Goals (out of scope for this project)
- Memory protection (PMP), process isolation, capabilities, microkernel structure.
- Virtual memory / paging (impossible without MMU anyway).
- Networking, Wi-Fi/BLE, TLS, cloud, OTA, AI.
- POSIX compatibility, dynamic app loading, a filesystem (beyond an optional toy).

### Principles
1. **Build it to understand it** — no black boxes; if we use it, we can explain it.
2. **One new concept per milestone** — never debug two unfamiliar things at once.
3. **The TRM is the spec** — drivers come from the Technical Reference Manual, not a
   copied HAL.
4. **Always runnable** — every milestone produces something you can observe on the
   board.
5. **Simple first** — cooperative before preemptive, static before dynamic.

---

## 2. Kernel Architecture — simple monolithic

**Decision: a single-binary, monolithic kernel.** Everything — scheduler, drivers,
your tasks — is linked into one image and runs in one address space at one privilege
level (machine mode). There is no user/kernel split, no isolation. Tasks are just
threads that cooperate.

**Why:** this is the simplest architecture that still teaches the real fundamentals,
and it's the most-documented path in existence (xv6, "write your own RTOS" guides,
OS courses). It lets us focus on the genuinely hard, universal ideas — context
switching and scheduling — without the extra load of memory protection or IPC.

**What the kernel provides:**
1. Boot + hardware init.
2. A scheduler (cooperative → preemptive).
3. Context switching between threads.
4. A timer tick + interrupt handling.
5. Synchronization primitives (mutex, semaphore, queue).
6. In-kernel drivers (UART, GPIO, timer) and a console.
7. A tiny runtime (`printf`-lite, panic handler, basic allocator).

That's a complete, real RTOS — and it's all we need to learn the fundamentals.

---

## 3. Boot & Memory Layout

No MMU, so memory management is **placement**, decided in the **linker script** — the
single source of truth for the memory map.

- **Boot flow:** silicon ROM → our image (with the correct ROM image header) → our
  `boot.S`. Startup code sets the stack pointer, zeroes `.bss`, copies `.data`,
  installs the trap vector (`mtvec`), then calls `kernel_main`.
- **Placement** (from the TRM address map): time-critical code in IRAM, read-only
  code/constants execute-in-place from flash, `.data`/`.bss`/stacks/heap in SRAM.
- **Per-thread stacks:** statically sized, placed by the linker. (A simple "paint the
  stack with a known pattern" trick lets us measure high-water marks and catch
  overflow — the from-scratch substitute for hardware protection.)

---

## 4. Memory Management (simple)

- **Mostly static.** Kernel objects (thread control blocks, queues) come from
  fixed-size arrays sized at build time → no fragmentation, no surprises.
- **One simple heap allocator** for the few things that need it: start with a
  **bump allocator** (alloc-only, dead simple), then graduate to a **free-list**
  allocator so `free()` works. Writing both is a great fundamentals exercise.
- No virtual memory, no protection — by design (see Non-Goals).

---

## 5. Threads & Scheduling (the core of the project)

- **Thread = the unit of execution**, described by a TCB (saved registers, stack
  pointer, state, priority).
- **Stage 1 — cooperative:** threads call `yield()`; scheduler picks the next
  runnable thread and context-switches. Teaches context switching cleanly, no timer
  needed yet.
- **Stage 2 — preemptive:** a **timer interrupt** triggers the scheduler, so threads
  are switched without cooperating. **Fixed-priority + round-robin** within a
  priority — simple and analyzable.
- **Context switch** is hand-written RV32 assembly (save callee/caller registers + PC
  to the old TCB, restore from the new). **This is the heart of the whole project** —
  the moment it works is the "I built an OS" moment.
- **Idle thread** runs when nothing else is runnable (later: sleep the core for
  power).

---

## 6. Interrupts & Timekeeping

- **Trap vector** (`mtvec`) dispatches exceptions (faults → panic with diagnostics)
  and interrupts (timer, UART, GPIO).
- **Timer:** use the SYSTIMER / `mtime`-style counter to generate a periodic tick;
  the tick drives preemption and `sleep()`/delays.
- **Rule:** keep interrupt handlers short — do the minimum, then let a thread do the
  real work. Teaches the top-half/bottom-half idea.

---

## 7. Synchronization

Build these ourselves, in order of difficulty:
- **Disabling/enabling interrupts** for the shortest critical sections.
- **Mutex** (with simple priority handling to avoid the worst inversion).
- **Counting semaphore.**
- **Message queue** (the bread-and-butter producer/consumer primitive).

A producer/consumer demo across two threads is the acceptance test.

---

## 8. Drivers & Console

- **In-kernel drivers**, written from the TRM by poking memory-mapped registers
  directly — no HAL:
  - **UART** (first — it's our console and our debugger).
  - **GPIO** (LED, buttons).
  - **Timer** (already needed for the scheduler).
  - Later, optional: **SPI flash**, **USB-Serial-JTAG**.
- **Console + logging:** our own `printf`-lite over UART, plus a **panic handler**
  that dumps registers/stack so faults are debuggable.

---

## 9. Developer Workflow & Tooling

- **Toolchain:** upstream `riscv32-unknown-elf-gcc` (or LLVM `--target=riscv32`),
  `rv32imc`. No vendor fork.
- **Build:** a simple `Makefile` (start) → CMake if it grows. Keep it transparent.
- **Image + flash:** ELF → ROM-format image (understand the header), flash via
  esptool serial **or** OpenOCD/JTAG. JTAG path avoids vendor tools entirely.
- **Debug:** OpenOCD + GDB over JTAG (set breakpoints, step the context switch!),
  plus UART prints.
- **Run without hardware:** `qemu-system-riscv32` for fast boot/scheduler iteration in
  CI and when the board isn't handy.
- **Tests:** host-compiled unit tests for portable logic (scheduler choice, queue,
  allocator); QEMU for boot/trap/scheduling; on-target smoke tests.

---

## 10. Reliability (lightweight, fundamentals only)

- **Panic handler** with register/stack dump → every fault is explainable.
- **Stack-painting** high-water marks to catch overflow without hardware protection.
- **Hardware watchdog** (later) to recover from hangs.
- Determinism via static allocation on hot paths.

(That's the appropriate level for a learning monolithic OS — no fault isolation,
which would require the protection mechanisms we've deferred.)

---

## 11. Repository Layout (proposed)

```
My_OS/
├─ arch/riscv32/   # boot.S, startup, context switch, trap entry, CSR access
├─ kernel/         # scheduler, threads, sync primitives, timekeeping
├─ drivers/        # uart, gpio, timer (direct register access from TRM)
├─ lib/            # printf-lite, string/mem helpers, allocator
├─ app/            # demo threads (blink, producer/consumer, shell)
├─ tools/          # image builder, flash scripts
├─ tests/          # host unit tests, qemu integration
├─ ld/             # linker scripts (the memory map)
└─ docs/           # DESIGN.md (this), ROADMAP.md, TRM notes
```

---

## 12. Implementation Roadmap (the learning path)

Each milestone is **runnable and demoable**, and introduces **one** new concept.

| # | Milestone | What you build & learn | Done when |
|---|---|---|---|
| **M0** | **Boot & blink** | Linker script, `boot.S` startup, ROM image header, flashing — the chip runs *our* code | LED blinks from our own image |
| **M1** | **Console** | UART driver from the TRM, `printf`-lite, panic handler | "hello from Ember" over serial |
| **M2** | **Traps & timer interrupt** | Trap vector, exception decode, periodic timer tick | Tick prints periodically; a fault prints a register dump |
| **M3** | **Context switch (cooperative)** | TCBs, RV32 save/restore asm, `yield()`, cooperative scheduler | Two threads alternate via `yield()` |
| **M4** | **Preemptive scheduler** | Timer-driven preemption, fixed-priority + round-robin, `sleep()` | Threads time-slice without cooperating; measured tick latency |
| **M5** | **Synchronization** | Critical sections, mutex, semaphore, message queue | Producer/consumer demo runs correctly |
| **M6** | **Memory allocator** | Bump allocator → free-list `malloc`/`free` | Allocator unit tests pass; threads use the heap |
| **M7** | **More drivers + a tiny shell** | GPIO driver, a simple command shell over UART | Type commands over serial to control LED / list threads |
| **M8** | **(Optional) polish** | Idle/low-power, watchdog, stack high-water reporting | System idles low-power; overflow is detected |

**End state:** a small, complete, preemptive multitasking OS you wrote entirely
yourself and fully understand. That is the goal of this project.

---

## 13. Out of Scope → a possible *second* project

These are deliberately **not** built here. They become a follow-on project once the
fundamentals above are solid:

- Memory protection (PMP), process isolation, **capability-based microkernel**.
- Message-passing IPC, user-mode drivers, fault containment/supervision.
- Networking / Wi-Fi (closed blobs), TLS, OTA, cloud, on-device AI.
- WASM app sandbox, dynamic app loading, filesystem.

A short note will be kept in `docs/IDEAS-next.md` so the ambition isn't lost — but it
stays out of *this* codebase.

---

## 14. Verification

- **Per-milestone acceptance** as in §12 (each is a concrete, observable result).
- **Host unit tests** (CI): scheduler selection, queue, allocator.
- **QEMU** (`qemu-system-riscv32`): boot, traps, scheduling — runnable without
  hardware.
- **On-target** (JTAG/serial): smoke tests; watch the context switch in GDB; measure
  tick/scheduling latency.

---

## 15. First Step on Approval

Begin **M0**: install the upstream RISC-V toolchain, write `ld/ember.ld`,
`arch/riscv32/boot.S`, a minimal `kernel_main`, and the flash tooling — and get an LED
blinking from our own image. This proves the from-scratch boot path everything else
stands on. We also write this document to `docs/DESIGN.md` and the roadmap to
`docs/ROADMAP.md`.
