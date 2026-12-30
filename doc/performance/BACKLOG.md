# Performance backlog

Consolidated list of potential size and memory improvements for hsmcpp. None of the items
are implemented unless the status says so. Measurement reports are in
[MEMORY.md](https://github.com/igor-krechetov/hsmcpp/blob/main/doc/performance/MEMORY.md); items are collected here so that every platform shares one list.

## How to extend

Add a row to the table with the next free `PERF-nnn` ID. Do not renumber existing items.
Fill in the source (platform, report and date of the measurement the idea came from), the
estimated gain with its unit, and the status (`proposed`, `accepted`, `in progress`,
`done`, `rejected`). An item that applies to several platforms keeps one row; list all
platforms in the Platform column.

## Items

| ID | Platform | Title | Estimated gain | Status | Source |
|---|---|---|---|---|---|
| PERF-001 | Arduino (ESP8266) | Make string handling optional | about 3-5 KB flash | proposed | [memory_arduino_esp8266.md](https://github.com/igor-krechetov/hsmcpp/blob/main/doc/performance/memory_arduino_esp8266.md), measured 2026-12-30 |
| PERF-002 | Arduino (ESP8266) | Replace `std::function` + `std::bind` callbacks | about 3-4 KB flash, less flash per callback signature | proposed | [memory_arduino_esp8266.md](https://github.com/igor-krechetov/hsmcpp/blob/main/doc/performance/memory_arduino_esp8266.md), measured 2026-12-30 |
| PERF-003 | Arduino (ESP8266) | Fixed-capacity containers instead of node-based containers | about 2 KB flash, most of the heap per element, no heap allocation after initialization | proposed | [memory_arduino_esp8266.md](https://github.com/igor-krechetov/hsmcpp/blob/main/doc/performance/memory_arduino_esp8266.md), measured 2026-12-30 |
| PERF-004 | Linux (relevant to all platforms) | Reduce per-transition allocations added in 1.2.0 (commit 3070d66, issue #43) | 6 allocations per transition (steady 15,000 -> 21,000 and payload 22,000 -> 28,000 allocations per 1000 transitions); higher `parallel_fanout` peak (+11% to +15%) | needs review | [memory_linux.md](https://github.com/igor-krechetov/hsmcpp/blob/main/doc/performance/memory_linux.md), measured 2026-12-30 |

## Details

### PERF-001: Make string handling optional

`getStateName()` and `getEventName()` are virtual, so the vtable keeps them and
`std::string` in the firmware even when traces are disabled. `Variant::toString()` (1.2 KB)
is pulled in through `Variant::toBool()`, which `executeStateAction()` calls for the
single-shot argument of `start_timer`. Making string conversion optional could save about
3-5 KB.

### PERF-002: Replace `std::function` + `std::bind` callbacks

Replacing them with member-function-pointer thunks could save about 3-4 KB, and less flash
per callback signature.

### PERF-003: Fixed-capacity containers

Fixed-capacity containers instead of `std::map` / `std::list` would save about 2 KB of
flash and most of the heap per element. This would also remove heap allocation after
initialization, which matters for safety-oriented projects.

### PERF-004: Reduce per-transition allocations added in 1.2.0

**Needs review for optimisation.** Commit 3070d66 (1.2.0, issue #43, transition
cancellation) added six heap allocations to every regular transition. They are not
platform specific: the same code runs on every platform, and the cost is larger where
`new` is expensive or heap use is restricted (embedded targets). It was first measured on
Linux (STD dispatcher, 2026-12-30).

Impact (`tests/memory/memory_benchmark`, requested bytes, same in Debug and Release):

| Value | 1.1.1 (old baseline) | 1.2.0 and later |
|---|---|---|
| `runtime_steady` allocations per 1000 transitions | 15,000 | 21,000 |
| `runtime_payload` allocations per 1000 transitions | 22,000 | 28,000 |
| `parallel_fanout` `peak_bytes`, n=10 / 50 / 100 | 6,552 / 22,232 / 41,832 | 7,264 / 25,504 / 48,304 |

The version that introduced the increase was found by building the benchmark with the
library sources of each revision (1.1.1 matches the old baseline exactly, 1.2.0 shows the
increase, 1.2.1 to 1.2.3 do not change it).

The six allocations, in `src/HsmImpl.cpp`:

1. `std::make_shared<EventCompletionInfo>()` per event, in `dispatchEvents()`.
2. Copy of `mActiveStates` into `EventCompletionInfo::activeStatesSnapshot`.
3. `std::make_shared<TransitionRollbackInfo>()` per regular transition, in
   `processExternalTransition()`.
4. Copy of `exitedStates` into `TransitionRollbackInfo::exitedStates`.
5. `enteredStates.emplace_back()` in the same record.
6. Temporary buffer of `std::stable_partition()` over the matching transitions in
   `doTransition()`.

**This breakdown comes from reading the diff of 3070d66. It is not a per-allocation
measurement.** The total (+6 per transition) is measured; the split into these six items is
not. Confirm it with an allocation trace before optimising.

Ideas to review:

- pool or reuse the completion and rollback records instead of allocating them per event
  and per transition;
- avoid the active-states snapshot copy (keep it only when a failed transition callback is
  registered, or use a fixed-size buffer);
- avoid the `stable_partition` buffer (for example partition in place without a buffer, or
  only when self-transitions are present);
- create rollback info only when cancellation is possible (the transition enters a
  composite or history state, or an entry callback is registered).
