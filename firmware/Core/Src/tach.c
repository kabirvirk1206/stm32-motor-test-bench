// tach.c : laser tachometer on TIM4 CH1 (PB6), input capture at 1 MHz.
// The slotted disc has 4 slots, so 4 edges per output-shaft turn.
// TIM4 is 16-bit and wraps every 65.536 ms, but at 11 RPM slots are ~1.36 s apart,
// so overflows are counted in software to extend the timer to 32 bits.
#include "bench.h"

#define MIN_PERIOD_US   2000UL       // shorter gaps = flicker at a slot edge, not a real slot
#define STOP_TIMEOUT_MS 8000UL       // no edge for 8 s = shaft stopped. Slots are 1024/rate s apart
                                     // (2.05 s at 500 steps/s), so 2 s read 0 RPM below ~512 steps/s

static TIM_HandleTypeDef *tim;
static volatile uint32_t wraps;                   // overflow count (upper bits of the time)
static volatile uint32_t last_ts;                 // time of the previous edge, us
static volatile uint32_t periods[TACH_SLOTS];     // last 4 slot-to-slot times = one full turn
static volatile uint8_t  pidx, pcount;
static volatile uint32_t last_edge_ms;

void tach_init(TIM_HandleTypeDef *htim)
{
    tim = htim;
    HAL_TIM_Base_Start_IT(tim);                   // update interrupt = overflow counter
    HAL_TIM_IC_Start_IT(tim, TIM_CHANNEL_1);
}

void tach_on_overflow(void)
{
    wraps++;
}

void tach_on_capture(TIM_HandleTypeDef *htim)
{
    uint32_t ccr = HAL_TIM_ReadCapturedValue(htim, TIM_CHANNEL_1);
    uint32_t w = wraps;
    // Edge right after a wrap: the overflow is still pending (HAL handles capture first),
    // so it isn't in `wraps` yet. A small capture value with the flag set means count it now.
    if (__HAL_TIM_GET_FLAG(htim, TIM_FLAG_UPDATE) && ccr < 0x8000) w++;
    uint32_t ts = (w << 16) | ccr;                // 32-bit time in us

    uint32_t period = ts - last_ts;
    if (pcount > 0 && period < MIN_PERIOD_US) return;   // ignore flicker, keep last_ts
    last_ts = ts;
    last_edge_ms = HAL_GetTick();
    if (pcount == 0) { pcount = 1; return; }      // first edge: nothing to measure yet
    periods[pidx] = period;
    pidx = (uint8_t)((pidx + 1) % TACH_SLOTS);
    if (pcount < TACH_SLOTS + 1) pcount++;
}

uint32_t tach_rpm_x100(void)
{
    if (pcount < TACH_SLOTS + 1) return 0;        // need a full turn of data
    if (HAL_GetTick() - last_edge_ms > STOP_TIMEOUT_MS) {
        pcount = 0;                               // stopped: start fresh next time
        return 0;
    }
    // Sum of 4 periods = time for one full turn. Averaging over a whole turn cancels
    // the small spacing errors between the printed slots.
    uint64_t turn_us = 0;
    for (int i = 0; i < TACH_SLOTS; i++) turn_us += periods[i];
    // RPM = 60 s / turn time. Times 100 for two decimals: 60e6 us * 100 / turn_us.
    return (uint32_t)(6000000000ULL / turn_us);
}
