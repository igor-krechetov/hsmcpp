# Memory tests

## memory_benchmark

Repeatable heap-usage measurement of hsmcpp (STD dispatcher, Linux, 64-bit).

**How it measures.** `AllocTracker.cpp` replaces global `operator new/delete` and counts the bytes the program
*requests*. Unlike `mallinfo2()` this covers all threads (including the dispatcher thread), ignores allocator
rounding/fragmentation and is deterministic.

**What it reports.** For each scenario (flat ring, flat ring with callbacks, hierarchy chain, parallel fan-out,
history groups, steady-state runtime with and without payload) at several sizes:

| metric | meaning |
|---|---|
| `dispatcher_bytes`, `hsm_ctor_bytes` | fixed cost of dispatcher / empty HSM |
| `reg_bytes`, `reg_allocs` | cost of `registerState/Transition/...` |
| `init_bytes` | cost of `initialize()` (includes entering the initial state) |
| `exec_bytes` | state kept after executing a transition |
| `peak_bytes` | max live bytes during the scenario |
| `leak_bytes` | live bytes left after destroying HSM and dispatcher (must be 0) |
| `steady_growth_bytes`, `allocs_per_1000_transitions` | runtime scenarios only |
| `per_unit.*` | bytes per state/transition from the two largest sizes (1/10 byte units in the baseline) |

**Gate.** `baseline.txt` holds the reference values. `--check` fails if any value grew by more than 2% + 32 bytes
(`peak_bytes` gets +512 bytes, as it depends on dispatcher timing), if a key is missing/new, or if anything leaks.
Decreases are reported as `improved`.

```
just memory                         # build + check against baseline
just memory_update_baseline         # re-measure; review the diff before committing
build/tests/memory/memory_benchmark # print results only
```

The baseline is valid for the default build (Debug, libstdc++, 64-bit). A different standard library or a
change of build options (e.g. `HSMBUILD_STRUCTURE_VALIDATION`, `HSMBUILD_DEBUGGING`) needs its own baseline.

## test_memory_footprint

The earlier `mallinfo2()` based tool. Kept for now; superseded by `memory_benchmark`.
