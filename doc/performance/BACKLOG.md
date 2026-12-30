# Performance backlog

Consolidated list of potential size and memory improvements for hsmcpp. None of the items
are implemented unless the status says so. Measurement reports are in
[MEMORY.md](MEMORY.md); items are collected here so that every platform shares one list.

## How to extend

Add a row to the table with the next free `PERF-nnn` ID. Do not renumber existing items.
Fill in the source (platform, report and date of the measurement the idea came from), the
estimated gain with its unit, and the status (`proposed`, `accepted`, `in progress`,
`done`, `rejected`). An item that applies to several platforms keeps one row; list all
platforms in the Platform column.

## Items

| ID | Platform | Title | Estimated gain | Status | Source |
|---|---|---|---|---|---|
| PERF-001 | Arduino (ESP8266) | Make string handling optional | about 3-5 KB flash | proposed | [MEMORY.md](MEMORY.md#arduino-esp8266), measured 2026-12-30 |
| PERF-002 | Arduino (ESP8266) | Replace `std::function` + `std::bind` callbacks | about 3-4 KB flash, less flash per callback signature | proposed | [MEMORY.md](MEMORY.md#arduino-esp8266), measured 2026-12-30 |
| PERF-003 | Arduino (ESP8266) | Fixed-capacity containers instead of node-based containers | about 2 KB flash, most of the heap per element, no heap allocation after initialization | proposed | [MEMORY.md](MEMORY.md#arduino-esp8266), measured 2026-12-30 |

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
