// bench.h : the four bench modules (servo, stepper, tachometer, current) and their settings.
#ifndef BENCH_H
#define BENCH_H

#include "stm32f4xx_hal.h"
#include <stdint.h>
#include <stdbool.h>

// ---- servo: TIM3 CH1 on PA6, 1 MHz tick, 20 ms period ----
void     servo_init(TIM_HandleTypeDef *htim);
void     servo_set_us(uint16_t pulse_us);        // clamped to 1000..2000 us
uint16_t servo_get_us(void);

// ---- stepper: TIM2 update interrupt, one half-step per interrupt ----
void     stepper_init(TIM_HandleTypeDef *htim);
void     stepper_set_rate(uint32_t steps_per_s); // 0 = stop and de-energize the coils
uint32_t stepper_get_rate(void);
void     stepper_on_tick(void);                  // call from TIM2's update interrupt

// ---- tachometer: TIM4 CH1 input capture on PB6, 4 slots per turn ----
#define TACH_SLOTS 4
void     tach_init(TIM_HandleTypeDef *htim);
void     tach_on_capture(TIM_HandleTypeDef *htim);
void     tach_on_overflow(void);
uint32_t tach_rpm_x100(void);                    // RPM * 100, 0 if stopped

// ---- current: ADC1 IN0 on PA0 through DMA, 1 ohm low-side shunt ----
void     current_init(ADC_HandleTypeDef *hadc);
void     current_on_dma_half(void);
void     current_on_dma_full(void);
int32_t  current_ma_x10(void);                   // mA * 10, offset removed
void     current_zero(void);                     // take the present reading as 0 mA
void     current_noise_test(void (*print)(const char *fmt, ...));

#endif
