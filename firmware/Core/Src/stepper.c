// stepper.c : 28BYJ-48 through a ULN2003, half-stepping from a timer interrupt.
// Coil pins: IN1 = PA10, IN2 = PB3, IN3 = PB5, IN4 = PB4.
// TIM2 counts at 1 MHz; each update interrupt writes the next of 8 coil patterns.
// Step rate r (half-steps/s) -> auto-reload = 1,000,000 / r - 1.
// The output shaft needs ~4096 half-steps per turn, so RPM = 60 * r / 4096.
#include "bench.h"

// Half-step sequence: 1 coil, 2 coils, 1 coil... Bits 0..3 = IN1..IN4.
static const uint8_t seq[8] = {0x1, 0x3, 0x2, 0x6, 0x4, 0xC, 0x8, 0x9};

static TIM_HandleTypeDef *tim;
static volatile uint8_t idx;
static uint32_t rate;

// Write one pattern with BSRR: the low 16 bits set pins, the high 16 bits reset them,
// in one write, so no read-modify-write can be interrupted halfway.
static void coils(uint8_t p)
{
    GPIOA->BSRR = (p & 0x1) ? GPIO_PIN_10 : (GPIO_PIN_10 << 16);
    uint32_t set = 0, clr = 0;
    if (p & 0x2) set |= GPIO_PIN_3; else clr |= GPIO_PIN_3;
    if (p & 0x4) set |= GPIO_PIN_5; else clr |= GPIO_PIN_5;
    if (p & 0x8) set |= GPIO_PIN_4; else clr |= GPIO_PIN_4;
    GPIOB->BSRR = set | (clr << 16);
}

void stepper_init(TIM_HandleTypeDef *htim)
{
    tim = htim;
    coils(0);                                     // all coils off at boot
}

void stepper_set_rate(uint32_t r)
{
    if (r == 0) {
        HAL_TIM_Base_Stop_IT(tim);
        coils(0);                                 // de-energize: an idle stepper still burns current and heats up
        rate = 0;
        return;
    }
    if (r > 2000) r = 2000;                       // far above stall; keeps ARR sane
    __HAL_TIM_SET_AUTORELOAD(tim, 1000000UL / r - 1);
    if (rate == 0) {
        __HAL_TIM_SET_COUNTER(tim, 0);
        HAL_TIM_Base_Start_IT(tim);
    }
    rate = r;
}

uint32_t stepper_get_rate(void)
{
    return rate;
}

void stepper_on_tick(void)
{
    idx = (uint8_t)((idx + 1) & 7);               // 0..7, wraps
    coils(seq[idx]);
}
