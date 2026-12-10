/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 */

/*
 * C++26 std::function_ref - non-owning callbacks.
 *
 * A std::function_ref<Signature> stores ONLY a reference to a callable:
 *
 *   - no heap allocation,
 *   - no ownership and no copy of the callable,
 *   - just two pointers of state on a 32-bit target (8 bytes on ESP32),
 *   - binds to lambdas (with or without captures), functors and free
 *     functions.
 *
 * The lifetime rules are the same as for any reference: the callable must
 * outlive every use of the std::function_ref. That is naturally satisfied
 * when the std::function_ref is a function parameter and the callback is
 * invoked during the call, which is exactly the intended use case for
 * driver APIs.
 */

#include <array>
#include <cstdint>
#include <cstdio>
#include <functional>

#if !defined(__cpp_lib_function_ref)
#error "std::function_ref is not available. It requires libstdc++ from GCC 16 \
(ESP-IDF toolchain esp-16.2.0) and C++26 (-std=gnu++26, which is the default)."
#endif

/* -------------------------------------------------------------------------
 * Part 1: the minimal example.
 * ---------------------------------------------------------------------- */

static void process_samples(std::function_ref<void(int)> callback)
{
    for (int i = 0; i < 10; ++i) {
        callback(i);
    }
}

/* -------------------------------------------------------------------------
 * Part 2: an embedded-style event driver.
 *
 * This is the pattern that matters on a microcontroller: a driver accepts a
 * callback for events (GPIO edges, UART bytes, timer ticks, ...) and invokes
 * it while the event is being handled. std::function_ref gives the API the
 * same "accept any callable" ergonomics as std::function, but without a heap
 * allocation and without taking ownership of the callback.
 * ---------------------------------------------------------------------- */

enum class EventSource : std::uint8_t {
    GPIO,
    UART,
    Timer,
};

struct Event {
    EventSource source;
    std::int32_t value;
};

static const char *event_source_name(EventSource source)
{
    switch (source) {
    case EventSource::GPIO:  return "GPIO";
    case EventSource::UART:  return "UART";
    case EventSource::Timer: return "Timer";
    }
    return "?";
}

class EventDriver {
public:
    /* The callback is accepted by value as a non-owning reference. */
    using Callback = std::function_ref<void(const Event &)>;

    void poll(Callback on_event) const
    {
        /* In a real driver these would come from an ISR, the UART RX FIFO
         * and a hardware timer. They are hard-coded here to keep the example
         * deterministic. */
        static constexpr std::array<Event, 5> events = {{
            {EventSource::GPIO,  1},
            {EventSource::UART,  7},
            {EventSource::Timer, 3},
            {EventSource::GPIO,  1},
            {EventSource::UART,  9},
        }};

        for (const auto &event : events) {
            on_event(event);
        }
    }
};

/* A stateful handler as a plain functor: anything with operator() works. */
struct EventCounter {
    std::uint32_t gpio  = 0;
    std::uint32_t uart  = 0;
    std::uint32_t timer = 0;
    std::int32_t  total = 0;

    void operator()(const Event &event)
    {
        switch (event.source) {
        case EventSource::GPIO:  ++gpio;  break;
        case EventSource::UART:  ++uart;  break;
        case EventSource::Timer: ++timer; break;
        }
        total += event.value;
    }
};

/* A free function also binds directly, without storing an object. */
static void print_event(const Event &event)
{
    std::printf("     %-5s event, value=%d\n",
                event_source_name(event.source),
                static_cast<int>(event.value));
}

static void demo_minimal(void)
{
    std::printf("1) Minimal snippet\n");

    int sum = 0;
    /* The lambda captures `sum` by reference. No allocation is performed.
     * The temporary lambda lives until the end of this full-expression, so
     * it remains valid for the whole process_samples() call. */
    process_samples([&](int value) {
        sum += value;
    });

    std::printf("   sum(0..9) = %d\n\n", sum);
    std::printf("   sizeof(std::function_ref<void(int)>) = %u bytes\n",
                static_cast<unsigned>(sizeof(std::function_ref<void(int)>)));
    std::printf("   sizeof(std::function<void(int)>)     = %u bytes\n\n",
                static_cast<unsigned>(sizeof(std::function<void(int)>)));
}

static void demo_driver(void)
{
    std::printf("2) Embedded-style driver callbacks\n");

    EventDriver driver;

    /* 2a. A functor with state. Passed by reference, so EventCounter is not
     *     copied and its counts are visible afterwards. */
    EventCounter counter;
    driver.poll(counter);
    std::printf("   functor: GPIO=%u UART=%u Timer=%u total=%d\n",
                static_cast<unsigned>(counter.gpio),
                static_cast<unsigned>(counter.uart),
                static_cast<unsigned>(counter.timer),
                static_cast<int>(counter.total));

    /* 2b. A capturing lambda. This is the usual ergonomic form: the state is
     *     on the stack, no std::function and no heap allocation involved. */
    std::int32_t gpio_value_sum = 0;
    driver.poll([&](const Event &event) {
        if (event.source == EventSource::GPIO) {
            gpio_value_sum += event.value;
        }
    });
    std::printf("   lambda:  sum of GPIO event values = %d\n",
                static_cast<int>(gpio_value_sum));

    /* 2c. A free function. */
    std::printf("   free function:\n");
    driver.poll(print_event);

    std::printf("\n");
}

extern "C" void app_main(void)
{
    std::printf("\n");
    std::printf("std::function_ref demo (C++26)\n");
    std::printf("=============================\n\n");

    demo_minimal();
    demo_driver();

    std::printf("All callbacks above are non-owning: none of them required a\n");
    std::printf("heap allocation or a copy of the callable.\n");
}
