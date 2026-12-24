// RP2040 Pro Micro: puts a JieLi chip into USB UBOOT mode. Nothing is written to the chip.
// v0.4. GP3 -100R- D+, GP2 -100R- D-, GP4 - button - GND, GP17 LED.
// Button starts a 30 s window; no reset is needed between attempts. Serial: '?' -> READY.
#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "hardware/sync.h"
#include "hardware/structs/sio.h"
#define PIN_DP 3
#define PIN_DM 2
#define PIN_BTN 4
#define PIN_LED 17
#define BTN_SECONDS 30
#define KEYFN(n) __not_in_flash_func(n)
static inline void hw_drive(int p) { sio_hw->gpio_oe_set = 1u << p; }
static inline void hw_release(int p) { sio_hw->gpio_oe_clr = 1u << p; }
static inline void hw_put(int p, int v) { if (v) sio_hw->gpio_set = 1u << p; else sio_hw->gpio_clr = 1u << p; }
static inline bool hw_read(int p) { return (sio_hw->gpio_in >> p) & 1; }
static inline uint32_t hw_now_us(void) { return timer_hw->timerawl; }
static inline void hw_delay_us(uint32_t us) { uint32_t t = timer_hw->timerawl; while (timer_hw->timerawl - t <= us) tight_loop_contents(); }
#include "key.h"

static volatile struct { uint32_t seconds, half; bool swap; } job;
static volatile bool busy, ok;
static volatile uint32_t keys, took, weak;

static void __not_in_flash_func(core1)(void) {
    for (;;) {
        while (!busy) tight_loop_contents();
        uint32_t irq = save_and_disable_interrupts();
        bool s = job.swap;
        ok = send_key(s ? PIN_DM : PIN_DP, s ? PIN_DP : PIN_DM, job.half, job.seconds * 1000000u, &keys, &took, &weak);
        restore_interrupts(irq);
        __dmb();
        busy = false;
    }
}
static void run(uint32_t sec) {
    printf("START: %lu s window, 10 us half-period\n", sec);
    job.seconds = sec; job.half = 10; job.swap = false;
    __dmb(); busy = true;
    while (busy) { gpio_put(PIN_LED, (time_us_32() / 60000) & 1); sleep_ms(1); }
    printf("%s; keys=%lu; elapsed=%lu ms; unpowered answers=%lu\n", ok ? "D+ HIGH (chip attached)" : "TIMEOUT", keys, took / 1000, weak);
    gpio_put(PIN_LED, ok);
}
int main(void) {
    for (int p = PIN_DM; p <= PIN_DP; p++) { gpio_init(p); gpio_pull_down(p); gpio_set_drive_strength(p, GPIO_DRIVE_STRENGTH_2MA); }
    gpio_init(PIN_BTN); gpio_pull_up(PIN_BTN);
    gpio_init(PIN_LED); gpio_set_dir(PIN_LED, GPIO_OUT);
    stdio_init_all();
    multicore_launch_core1(core1);
    bool armed = false;
    for (;;) {
        if (gpio_get(PIN_BTN)) armed = true;
        else if (armed) { sleep_ms(25); if (!gpio_get(PIN_BTN)) { armed = false; run(BTN_SECONDS); } }
        if (getchar_timeout_us(1000) == '?') printf("READY v0.4 DP=%d DM=%d\n", gpio_get(PIN_DP), gpio_get(PIN_DM));
    }
}
