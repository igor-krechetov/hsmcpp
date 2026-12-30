# hsmcpp memory report

Memory cost of hsmcpp, reported separately for each platform. Numbers from different
platforms are not comparable: they use different compilers, standard libraries,
word sizes and measurement methods.

| Platform | Measured | Method | Section |
|---|---|---|---|
| Arduino (ESP8266, NodeMCU v3) | 2026-12-30, hsmcpp 1.2.3 | real hardware, flash/RAM from the linker, heap from `ESP.getFreeHeap()` | [Arduino (ESP8266)](#arduino-esp8266) |
| Linux (x86-64, STD dispatcher) | 2026-12-30, hsmcpp 1.2.3 + unreleased | `tests/memory/memory_benchmark`, requested heap bytes | [Linux](#linux) |

Potential improvements: [BACKLOG.md](BACKLOG.md).

## Arduino (ESP8266)

Measured on 2026-12-30 with hsmcpp 1.2.3 on real hardware. The scripts used are in
[esp8266/](esp8266/), so the numbers can be reproduced on another board or version.

### Summary

| | Flash | Static RAM | Heap |
|---|---|---|---|
| hsmcpp fixed cost (engine, dispatcher, timers) | 37.5 KB | 0.8 KB | 1.7 KB |
| Each plain state | 41 B | ~3 B | 72 B |
| Each plain transition | 52 B | ~3 B | 80 B |

The fixed cost is paid once per firmware. A second state machine adds only its own states,
transitions and callbacks.

Example: a machine with 20 states (each with a state-changed callback) and 30 transitions
(10 of them with a callback) needs roughly 37.5 + 3.3 = **41 KB flash** and
1.7 + 4.3 = **6 KB heap**.

### Setup

| | |
|---|---|
| Board | NodeMCU v3 (ESP8266EX, 160 MHz, 80 KB RAM, 4 MB flash) |
| PlatformIO platform | espressif8266 4.2.1 |
| Arduino core | framework-arduinoespressif8266 3.30102.0 |
| Toolchain | xtensa-lx106-elf GCC 10.3.0 (toolchain-xtensa 2.100300.220621) |
| Compiler flags | core defaults: `-Os -fno-exceptions -fno-rtti`, section garbage collection |
| hsmcpp | 1.2.3 from the PlatformIO registry (`HSM_DISABLE_THREADSAFETY`, Arduino dispatcher) |

- **Flash** and **static RAM** are the "Flash used" and "RAM used" values PlatformIO
  reports after linking. Flash is `.irom0.text + .text + .text1 + .data + .rodata`;
  static RAM is `.data + .rodata + .bss` (the ESP8266 keeps `.rodata` in RAM).
- **Heap** is `ESP.getFreeHeap()` read on the board before `new BlinkHSM()` and after
  `initialize()`. The ESP8266 heap allocates in 8-byte blocks, so heap values are
  multiples of 8.

### Fixed cost

The baseline is an empty sketch that blinks the LED with `delay()`. It is compared
with [examples/09_arduino/01_blink](../../examples/09_arduino/01_blink): 3 states,
3 transitions, 1 timer and 2 state callbacks.

| | Empty sketch | hsmcpp blink | Difference |
|---|---|---|---|
| Flash | 261,543 B | 299,083 B | **+37,540 B** |
| Static RAM | 28,104 B | 28,896 B | **+792 B** |
| Heap after `initialize()` | | | **1,640 B** |
| Heap while running (one active timer) | | | **1,712 B** |

#### Where the flash goes

Symbols present only in the hsmcpp build, grouped with
[esp8266/symbol_breakdown.py](esp8266/symbol_breakdown.py):

| Part | Flash |
|---|---|
| HSM engine (transition resolution, history, entry points, actions) | 11.4 KB |
| Event dispatcher (event queue, timers, handler registry) | 6.4 KB |
| `std::function` / `std::bind` wrappers for callbacks | 5.2 KB |
| `hsmcpp::Variant` (typed transition and action arguments) | 5.1 KB |
| Other libc and Arduino core (includes `strtoll`, used by `Variant`) | 2.9 KB |
| `std::string` | 2.0 KB |
| `std::map` / `std::list` / `std::vector` / `shared_ptr` instantiations | 2.5 KB |
| Other libstdc++ | 1.0 KB |
| Generated `BlinkHsmBase` and the user class | 1.3 KB |

Only the last row depends on the state machine. Everything else is shared by all
state machines in the firmware.

### Cost per element

Each kind of element was added 10 and 20 times to the blink machine, using
[esp8266/bench_elements.py](esp8266/bench_elements.py). The cost per element is
`(value at 20 - value at 10) / 10`. The results were linear in all cases.

| Element | Flash per element | Heap per element | One-time flash on first use |
|---|---|---|---|
| State, no callbacks | 41 B | 72 B | — |
| State with state-changed callback | 68 B | 88 B | — |
| State with entering and exiting callbacks | 102 B | 104 B | — |
| Substate (state inside a composite state) | 49 B | 104 B | ~630 B (first composite state, includes the parent) |
| Transition, no callbacks (with its own event) | 52 B | 80 B | — |
| Transition with a callback | 71 B | 96 B | ~220 B |
| Transition with a condition | 74 B | 96 B | ~240 B |

Notes:

- Every element also adds about 3 B of static RAM. This is most likely its name
  string in the generated `getStateName()` / `getEventName()`, since the ESP8266
  keeps string constants in RAM.
- Each transition in the test had its own event, so the transition rows include
  the event's cost.
- "One-time flash on first use" is the template code instantiated by the first
  element of that kind. It is not repeated.
- Heap per element is larger than flash per element. Each registered element
  allocates nodes in `std::map` / `std::list`.

### Reproducing

```bash
pip install platformio
# fixed cost: build the empty sketch and examples/09_arduino/01_blink for the same board, then
python3 doc/performance/esp8266/symbol_breakdown.py \
    --nm ~/.platformio/packages/toolchain-xtensa/bin/xtensa-lx106-elf-nm \
    empty/.pio/build/nodemcuv2/firmware.elf blink/.pio/build/nodemcuv2/firmware.elf
# cost per element: needs a board connected over USB (builds, flashes and reads 15 variants)
python3 doc/performance/esp8266/bench_elements.py --port /dev/ttyUSB0
```

`bench_elements.py` adds `Serial` output to the sketch to report the heap, so its
absolute flash values are about 5 KB higher than the example's. This offset is the
same in every variant and does not affect the cost per element.

Potential improvements found during this analysis are tracked in [BACKLOG.md](BACKLOG.md).

---

## Linux

Heap usage of hsmcpp with the STD dispatcher, measured on 2026-12-30 with
`tests/memory/memory_benchmark`, in Release and in Debug mode. The tables below are the
Release run; the full output of both runs is in
[linux/memory_benchmark_2026-12-30_release.txt](linux/memory_benchmark_2026-12-30_release.txt) and
[linux/memory_benchmark_2026-12-30_debug.txt](linux/memory_benchmark_2026-12-30_debug.txt).

### Setup

| | |
|---|---|
| OS | Ubuntu 22.04.5 LTS, kernel 6.8.0-163-generic, x86-64 |
| Compiler | g++ 11.4.0, libstdc++ |
| Build | Release (`-O3`) and Debug, `-DCMAKE_CXX_STANDARD=11`, default options |
| Dispatcher | `HsmEventDispatcherSTD` (own thread) |
| hsmcpp | 1.2.3 plus the unreleased `tests/memory` benchmark (branch `doc/memory-report`) |
| Command | `build/tests/memory/memory_benchmark` (the `just memory` recipe runs the same binary with `--check tests/memory/baseline.txt`) |
| Release build | the `justfile` hardcodes `-DCMAKE_BUILD_TYPE=Debug` and has no build-type variable, so a copy of it with `Release` was used: `just --justfile <copy> --working-directory . build` |

**Method.** `AllocTracker.cpp` replaces the global `operator new/delete` and counts the
bytes the program *requests*. This covers all threads, including the dispatcher thread,
ignores allocator rounding and fragmentation, and is deterministic. Values are heap bytes
on a 64-bit build. Flash/binary size was not measured in this run (see
[binary_footprint.txt](binary_footprint.txt) for an older, separate measurement).

### Release and Debug

The benchmark counts *requested* bytes, so the build type does not change the results.
Every deterministic value is identical in Release and Debug. Only the values that depend on
dispatcher thread timing differ slightly.

| Value | Debug | Release |
|---|---|---|
| Dispatcher, empty machine, `reg_bytes`, `init_B`, `total_B` (all scenarios) | as in the tables below | identical |
| Operation cost table (allocations, requested, retained, peak) | as in the table below | identical |
| `runtime_steady` allocations per 1000 transitions | 21,000 | 21,000 |
| `runtime_payload` allocations per 1000 transitions, n=10 / n=100 | 28,000 / 28,000 | 28,076 / 28,010 |
| `runtime_payload` peak_bytes, n=10 / n=100 | 5,870 / 29,630 | 6,251 / 30,059 |

### Summary

| | Heap |
|---|---|
| Dispatcher (`HsmEventDispatcherSTD`) | 728 B |
| Empty state machine object | 1,104 B |
| `initialize()` of a flat machine (enters the initial state) | 320 B |
| State + its transition (registered, no callbacks) | 264 B |
| State + its transition, with 3 state callbacks and 1 transition callback | 424 B |
| One simple transition at runtime (`A -> B`) | 992 B requested in 21 allocations, 0 B retained |
| Heap growth while running | 0 B (`steady_growth_bytes=0`) |
| Leaks after destroying the machine and dispatcher | 0 B in all scenarios |

The fixed cost of dispatcher plus empty machine is 1,832 B.

Derived from the size table below (not measured separately): a state costs about 136 B and
each transition about 128 B, assuming all transitions cost the same. A machine with
100 states and 200 transitions needs 41,352 B in total.

### Size of a flat machine

N states, 2N transitions (ring forward and backward). `total_B` includes the fixed cost,
which is why small machines have a high cost per state.

No callbacks:

| States | Transitions | reg_bytes | allocs | init_B | total_B | peak_B | B/state |
|---|---|---|---|---|---|---|---|
| 3 | 6 | 1,176 | 9 | 320 | 3,328 | 4,016 | 1,109 |
| 10 | 20 | 3,920 | 30 | 320 | 6,072 | 6,760 | 607 |
| 50 | 100 | 19,600 | 150 | 320 | 21,752 | 22,440 | 435 |
| 100 | 200 | 39,200 | 300 | 320 | 41,352 | 42,040 | 413 |

With 3 state callbacks and 1 transition callback per state (32 B captures):

| States | Transitions | reg_bytes | allocs | init_B | total_B | peak_B | B/state |
|---|---|---|---|---|---|---|---|
| 3 | 6 | 1,656 | 24 | 320 | 3,808 | 4,528 | 1,269 |
| 10 | 20 | 5,520 | 80 | 320 | 7,672 | 8,392 | 767 |
| 50 | 100 | 27,600 | 400 | 320 | 29,752 | 30,472 | 595 |
| 100 | 200 | 55,200 | 800 | 320 | 57,352 | 58,072 | 573 |

Columns: `reg_bytes` is the cost of the `registerState/Transition/...` calls, `allocs` the
number of allocations they make, `init_B` the cost of `initialize()`, `peak_B` the maximum
live bytes during the scenario.

### Scenarios

Per-unit values are calculated from the two largest sizes of each scenario.

| Scenario | Sizes (n) | Per unit, registration | Per unit, initialize | Per unit, first execution | Peak at largest n |
|---|---|---|---|---|---|
| `flat_ring` (1 state + 1 transition per unit) | 10, 100, 1000 | 264 B | 0 B | 0 B | 266,840 B (n=1000) |
| `flat_ring_callbacks` | 10, 100, 1000 | 424 B | 0 B | 0 B | 426,904 B (n=1000) |
| `hierarchy_chain` (nested composite states) | 20, 50, 100 | 264 B | 24 B | 0 B | 35,712 B (n=100) |
| `parallel_fanout` (parallel regions) | 10, 50, 100 | 264 B | 0 B | 24 B | 48,304 B (n=100) |
| `history_groups` | 10, 50, 100 | 848 B | 0 B | 0 B | 87,760 B (n=100) |

Runtime scenarios (steady state, no growth, `leak_bytes=0`):

| Scenario | Allocations per 1000 transitions | Heap growth |
|---|---|---|
| `runtime_steady` | 21,000 | 0 B |
| `runtime_payload` (transition with a payload) | 28,000 | 0 B |

### Cost of one operation

Steady state, average of 20 runs, dispatcher thread included.

| Operation | Allocations | Requested | Retained | Peak |
|---|---|---|---|---|
| simple transition `A -> B` | 21 | 992 B | 0 B | 688 B |
| simple transition `B -> A` | 21 | 992 B | 0 B | 688 B |
| into composite `A -> P` (enters substate `C1`) | 35 | 1,632 B | 24 B | 856 B |
| out of composite `P/C1 -> A` | 26 | 1,112 B | -24 B | 784 B |
| cancelled, from composite (`X` rejects entry) | 22 | 944 B | 0 B | 680 B |
| cancelled, from composite (`R` rejects entry) | 22 | 944 B | 0 B | 680 B |
| cancelled, into composite (entry child rejects) | 33 | 1,584 B | 0 B | 856 B |

The active state stayed `C1` after both cancelled transitions.

### Baseline check

`tests/memory/baseline.txt` was updated on 2026-12-30 to the Release results of hsmcpp 1.2.3
(`just memory_update_baseline`, run with a Release build). `just memory` passes against it.

Before the update, `just memory` failed in both Debug and Release (8 values each) because
the baseline was recorded on a branch based on 1.1.1. Registration, initialization and leak
values matched. The values that changed:

| Value | Old baseline (1.1.1) | New baseline |
|---|---|---|
| `runtime_steady.{10,100}.allocs_per_1000_transitions` | 15,000 | 21,000 |
| `runtime_payload.{10,100}.allocs_per_1000_transitions` | 22,000 | 28,000 |
| `parallel_fanout.{10,50,100}.peak_bytes` | 6,552 / 22,232 / 41,832 | 7,264 / 25,504 / 48,304 |
| `runtime_payload.10.peak_bytes` | 5,654 | 5,870 |

Most other `peak_bytes` values also moved by +216 B or -120 B (within the tolerance).

Timing-dependent values. Over 6 runs, `runtime_payload.10.peak_bytes` was 5,870 (4 runs)
or 6,227 (2 runs), and 6,251 to 6,491 in two earlier runs. The baseline records 5,870.
The `--check` tolerance for `peak_bytes` (2% + 32 B + 512 B) covers the observed spread, so
no change to the check was needed. Allocations per 1000 transitions can vary by a few units
(for example 21,000 to 21,004).

The increase in allocations is tracked as PERF-004 in [BACKLOG.md](BACKLOG.md) (status:
needs review). It is not a regression that the baseline update fixes; the update only
records the 1.2.x behavior.

**Cause of the increase.** The old baseline was recorded on a branch based on 1.1.1. Building the benchmark
with the library sources of each revision shows that 1.1.1 (7a16d14) reproduces the baseline
exactly, and the increase appears with commit 3070d66 (1.2.0, issue 43, transition
cancellation). 1.2.1, 1.2.2 and 1.2.3 do not change it. The +6 allocations per transition
match these additions in 1.2.0 (identified by reading the diff, not measured one by one):
a shared completion record per event (`EventCompletionInfo`) with a copy of the
active-states list; a shared rollback record per regular transition
(`TransitionRollbackInfo`) with a copy of the exited-states list and a node in its
entered-states list; and a `std::stable_partition()` over the matching transitions, which
allocates a temporary buffer. The larger `parallel_fanout` peak comes from the same
per-branch records. `runtime_payload.10.peak_bytes` depends on dispatcher timing.

### Reproducing

```bash
just build
build/tests/memory/memory_benchmark          # print the results
just memory                                  # compare with tests/memory/baseline.txt
```

See [tests/memory/README.md](../../tests/memory/README.md) for the metric definitions.
