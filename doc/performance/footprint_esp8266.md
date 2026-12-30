# Memory footprint on ESP8266 (Arduino)

Measured on 2026-12-30 with hsmcpp 1.2.3 on real hardware. The scripts used are in
[esp8266/](esp8266/), so the numbers can be reproduced on another board or version.

## Summary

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

## Setup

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

## Fixed cost

The baseline is an empty sketch that blinks the LED with `delay()`. It is compared
with [examples/09_arduino/01_blink](../../examples/09_arduino/01_blink): 3 states,
3 transitions, 1 timer and 2 state callbacks.

| | Empty sketch | hsmcpp blink | Difference |
|---|---|---|---|
| Flash | 261,543 B | 299,083 B | **+37,540 B** |
| Static RAM | 28,104 B | 28,896 B | **+792 B** |
| Heap after `initialize()` | | | **1,640 B** |
| Heap while running (one active timer) | | | **1,712 B** |

### Where the flash goes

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

## Cost per element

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

## Reduction opportunities

These were found while analyzing the numbers above. None are implemented.

1. **String handling is always linked.** `getStateName()` and `getEventName()`
   are virtual, so the vtable keeps them and `std::string` in the firmware even
   when traces are disabled. `Variant::toString()` (1.2 KB) is pulled in through
   `Variant::toBool()`, which `executeStateAction()` calls for the single-shot
   argument of `start_timer`. Making string conversion optional could save
   about 3–5 KB.
2. **`std::function` + `std::bind` for callbacks.** Replacing them with
   member-function-pointer thunks could save about 3–4 KB, and less flash per
   callback signature.
3. **Node-based containers.** Fixed-capacity containers instead of `std::map` /
   `std::list` would save about 2 KB of flash and most of the heap per element.
   This would also remove heap allocation after initialization, which matters
   for safety-oriented projects.

## Reproducing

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
