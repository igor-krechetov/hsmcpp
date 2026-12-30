# hsmcpp memory report

Memory cost of hsmcpp, reported separately for each platform. Numbers from different
platforms are not comparable: they use different compilers, standard libraries,
word sizes and measurement methods.

| Platform | Measured | Method | Report |
|---|---|---|---|
| Arduino (ESP8266, NodeMCU v3) | 2026-12-30, hsmcpp 1.2.3 | real hardware, flash/RAM from the linker, heap from `ESP.getFreeHeap()` | [memory_arduino_esp8266.md](memory_arduino_esp8266.md) |
| Linux (x86-64, STD dispatcher) | 2026-12-30, hsmcpp 1.2.3 + unreleased | `tests/memory/memory_benchmark`, requested heap bytes | [memory_linux.md](memory_linux.md) |
