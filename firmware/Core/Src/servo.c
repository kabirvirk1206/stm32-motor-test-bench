// servo.c : SG90 servo on TIM3 CH1 (PA6).
// TIM3 runs at 84 MHz; prescaler 83 divides it to 1 MHz, so one count = 1 us.
// Auto-reload 19,999 makes the period 20,000 us = 20 ms (50 Hz). CCR1 = pulse width in us.
#include "bench.h"

static TIM_HandleTypeDef *tim;
static uint16_t pulse = 1500;

void servo_init(TIM_HandleTypeDef *htim)
{
    tim = htim;
    servo_set_us(1500);                          // start centred (90 degrees)
    HAL_TIM_PWM_Start(tim, TIM_CHANNEL_1);
}

void servo_set_us(uint16_t us)
{
    if (us < 1000) us = 1000;                    // 0 degrees
    if (us > 2000) us = 2000;                    // 180 degrees
    pulse = us;
    // Preload is on, so the new width takes effect at the next period, never mid-pulse.
    __HAL_TIM_SET_COMPARE(tim, TIM_CHANNEL_1, us);
}

uint16_t servo_get_us(void)
{
    return pulse;
}
