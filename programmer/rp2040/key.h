// JieLi USB_KEY sender core. Hooks (hw_*) are supplied by main.c or by the host test.
// Protocol: 0x16EF, MSB first, D+ = clock, D- = data, sampled on the rising edge of D+.
// Approach follows vv7r/deck-macropad (MIT) and kagaimiq/jielie documentation.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#define USB_KEY 0x16EFu
#define LOW_HOLD_US 3     // discharge the line before releasing it (v0.1 released it at once)
#define CONFIRM_US 300    // the chip holds D+ high; PC packets last only a few us
#define HOLD_US 400000    // an answer must last this long with the lines released, see stays_attached
// An unpowered chip is fed through its D+/D- pins by the key itself: after ~0.9 s it wakes up,
// takes the key and answers, then dies as soon as the lines are released. Only a chip that has
// its real supply keeps D+ up (short gaps are normal: bus resets and packets from the PC).
static inline bool KEYFN(stays_attached)(int clk) {
    uint32_t hi = 0, n = 0, t0 = hw_now_us();
    while (hw_now_us() - t0 < HOLD_US) { hi += hw_read(clk); n++; hw_delay_us(20); }
    return hi * 10 >= n * 6;
}
static inline bool KEYFN(chip_attached)(int clk) {
    hw_delay_us(LOW_HOLD_US);
    hw_release(clk);
    hw_delay_us(4);
    if (!hw_read(clk)) return false;
    uint32_t hi = 0, n = 0, t0 = hw_now_us();
    while (hw_now_us() - t0 < CONFIRM_US) { hi += hw_read(clk); n++; hw_delay_us(1); }
    return hi * 10 >= n * 7;
}
static bool KEYFN(send_key)(int clk, int dat, uint32_t half_us, uint32_t span_us, volatile uint32_t *keys, volatile uint32_t *took, volatile uint32_t *weak) {
    bool ok = false;
    uint32_t t0 = hw_now_us();
    *keys = 0; *weak = 0;
    hw_put(clk, 0); hw_put(dat, 1); hw_drive(dat);
    while (!ok && hw_now_us() - t0 < span_us) {
        for (int i = 15; i >= 0; i--) {
            hw_put(dat, (USB_KEY >> i) & 1);
            hw_put(clk, 0);
            hw_drive(clk);
            hw_delay_us(half_us);
            hw_put(clk, 1);
            hw_delay_us(half_us);
            hw_put(clk, 0);
            if (chip_attached(clk)) {
                hw_release(dat);
                ok = stays_attached(clk);
                if (!ok) { ++*weak; hw_put(clk, 0); hw_drive(clk); hw_drive(dat); }
                break;
            }
        }
        if (!ok) { ++*keys; hw_delay_us(2 * half_us); }
    }
    hw_release(clk);
    hw_release(dat);
    *took = hw_now_us() - t0;
    return ok;
}
