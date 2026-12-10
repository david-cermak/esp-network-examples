| Supported Targets | ESP32 | ESP32-C2 | ESP32-C3 | ESP32-C5 | ESP32-C6 | ESP32-C61 | ESP32-H2 | ESP32-H21 | ESP32-H4 | ESP32-P4 | ESP32-S2 | ESP32-S3 | ESP32-S31 |
| ----------------- | ----- | -------- | -------- | -------- | -------- | --------- | -------- | --------- | -------- | -------- | -------- | -------- | --------- |

# Example: C++26 `std::function_ref` — non-owning callbacks

(See the README.md file in the upper level 'examples' directory for more information about examples.)

This example demonstrates `std::function_ref`, introduced in C++26 and
available in the GCC 16 toolchain shipped with this version of ESP-IDF
(`esp-16.2.0_20261109`, libstdc++ `__cpp_lib_function_ref == 202603L`).

`std::function_ref` is a light-weight, **non-owning** callable wrapper. Unlike
`std::function`, it does not own or copy the callable and it never allocates.
It only stores a reference to a callable, so it is ideal for callback
parameters in embedded driver APIs.

## What the example shows

1. **The minimal snippet** — `process_samples()` accepts
   `std::function_ref<void(int)>` and is called with a capturing lambda.
2. **An embedded-style event driver** — `EventDriver::poll()` accepts a
   `std::function_ref<void(const Event &)>` and invokes it for simulated GPIO,
   UART and timer events. The same API is used with:
   * a stateful functor (`EventCounter`),
   * a capturing lambda,
   * a plain free function.
3. **The cost** — the example prints `sizeof(std::function_ref<...>)` next to
   `sizeof(std::function<...>)`. On a 32-bit ESP target `std::function_ref` is
   8 bytes (two pointers), while `std::function` is larger.

## Why it matters on a microcontroller

Passing a callback does not have to mean heap allocation or ownership:

* `std::function` may allocate when the callable is too large for its inline
  buffer, and it owns a copy of the callable.
* `std::function_ref` is a non-owning reference: no allocation, no copy, and
  cheap to pass by value. The trade-off is that the referenced callable must
  stay alive for as long as the `std::function_ref` is used.

The intended pattern is to take `std::function_ref` **as a function
parameter** and invoke it within that call. Do not store a `std::function_ref`
for later use unless you can guarantee that the callable outlives it.

## Requirements

* ESP-IDF with the GCC 16 toolchain (`esp-16.2.0_20261109` or newer).
  C++26 support is required for `std::function_ref`.
* ESP-IDF compiles C++ with `-std=gnu++26` by default, so no extra build flag
  is needed.
* No extra `sdkconfig` options are required.

## How to use example

### Build and Flash

Build the project and flash it to the board, then run the monitor tool to view
the serial output:

```
idf.py -p PORT flash monitor
```

(Replace PORT with the name of the serial port to use.)

(To exit the serial monitor, type ``Ctrl-]``.)

See the Getting Started Guide for full steps to configure and use ESP-IDF to
build projects.

## Example Output

```
std::function_ref demo (C++26)
=============================

1) Minimal snippet
   sum(0..9) = 45

   sizeof(std::function_ref<void(int)>) = 8 bytes
   sizeof(std::function<void(int)>)     = 16 bytes

2) Embedded-style driver callbacks
   functor: GPIO=2 UART=2 Timer=1 total=21
   lambda:  sum of GPIO event values = 2
   free function:
     GPIO  event, value=1
     UART  event, value=7
     Timer event, value=3
     GPIO  event, value=1
     UART  event, value=9

All callbacks above are non-owning: none of them required a
heap allocation or a copy of the callable.
```
