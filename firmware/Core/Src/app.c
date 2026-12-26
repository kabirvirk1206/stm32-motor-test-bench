// app.c : bench main loop. Commands in over USART2, CSV telemetry out every 100 ms.
// Commands (type in PuTTY, end with Enter):
//   r500  step rate 500 half-steps/s     s     stop the stepper (coils off)
//   v1500 servo pulse 1500 us            w     start the sweep to stall (or press the blue button)
//   x     stop the sweep and the motor   z     zero the current reading (motor stopped)
//   n     noise test (before/after)      h     help
// CSV line: t_ms,step_rate,rpm,current_ma
#include "main.h"
#include "app.h"
#include "bench.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>

extern UART_HandleTypeDef huart2;   // ST-LINK virtual COM port, 115200
extern TIM_HandleTypeDef  htim2;    // stepper tick
extern TIM_HandleTypeDef  htim3;    // servo PWM
extern TIM_HandleTypeDef  htim4;    // tachometer capture
extern ADC_HandleTypeDef  hadc1;    // shunt voltage

#define LOG_PERIOD_MS   100
#define SWEEP_START     500        // half-steps/s (slow rates need a longer tach timeout)
#define SWEEP_STEP      50
#define SWEEP_END       1200       // past the stall (~750)
#define SWEEP_DWELL_MS  15000      // hold each rate 15 s: one turn takes 8.2 s at 500 steps/s

static uint32_t last_log_ms, sweep_ms;
static bool sweeping;
static bool btn_was_down;
static uint32_t btn_ms;

// Command line: filled one byte at a time by the UART receive interrupt.
static uint8_t  rx_byte;
static char     cmd[16];
static volatile uint8_t cmd_len;
static volatile bool    cmd_ready;

static void out(const char *fmt, ...)
{
    char b[96];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    if (n > (int)sizeof b - 1) n = sizeof b - 1;
    HAL_UART_Transmit(&huart2, (uint8_t *)b, (uint16_t)n, 50);
}

static void help(void)
{
    out("# r<rate> s v<us> w x z n h\r\n");
}

void app_init(void)
{
    servo_init(&htim3);
    stepper_init(&htim2);
    tach_init(&htim4);
    current_init(&hadc1);
    HAL_UART_Receive_IT(&huart2, &rx_byte, 1);
    out("t_ms,step_rate,rpm,current_ma\r\n");    // CSV header: never change the column order
}

// ---------- interrupt callbacks (HAL calls these by name) ----------
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == TIM2) stepper_on_tick();
    else if (htim->Instance == TIM4) tach_on_overflow();
}

void HAL_TIM_IC_CaptureCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == TIM4) tach_on_capture(htim);
}

void HAL_ADC_ConvHalfCpltCallback(ADC_HandleTypeDef *hadc) { (void)hadc; current_on_dma_half(); }
void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *hadc)     { (void)hadc; current_on_dma_full(); }

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance != USART2) return;
    char c = (char)rx_byte;
    if (c == '\r' || c == '\n') {
        if (cmd_len > 0) { cmd[cmd_len] = '\0'; cmd_ready = true; }
    } else if (!cmd_ready && cmd_len < sizeof cmd - 1) {
        cmd[cmd_len++] = c;
    }
    HAL_UART_Receive_IT(&huart2, &rx_byte, 1);   // arm for the next byte
}

// ---------- main loop ----------
static void start_sweep(void)
{
    sweeping = true;
    sweep_ms = HAL_GetTick();
    stepper_set_rate(SWEEP_START);
    out("# sweep start\r\n");
}

static void stop_all(void)
{
    sweeping = false;
    stepper_set_rate(0);
    out("# stopped\r\n");
}

static void run_command(void)
{
    long v = atol(&cmd[1]);
    switch (cmd[0]) {
    case 'r': stepper_set_rate((uint32_t)(v < 0 ? 0 : v)); break;
    case 's': stepper_set_rate(0);                         break;
    case 'v': servo_set_us((uint16_t)v);                   break;
    case 'w': start_sweep();                               break;
    case 'x': stop_all();                                  break;
    case 'z': current_zero(); out("# current zeroed\r\n"); break;
    case 'n': current_noise_test(out);                     break;
    default:  help();                                      break;
    }
}

void app_loop(void)
{
    uint32_t now = HAL_GetTick();

    if (cmd_ready) {
        run_command();
        cmd_len = 0;
        cmd_ready = false;
    }

    // Blue button (active low): press to start or stop the sweep. 50 ms debounce.
    bool down = (HAL_GPIO_ReadPin(B1_GPIO_Port, B1_Pin) == GPIO_PIN_RESET);
    if (down && !btn_was_down && now - btn_ms > 50) {
        btn_ms = now;
        if (sweeping) stop_all(); else start_sweep();
    }
    btn_was_down = down;

    // Sweep: +50 steps/s every 5 s until the end rate.
    if (sweeping && now - sweep_ms >= SWEEP_DWELL_MS) {
        sweep_ms = now;
        uint32_t next = stepper_get_rate() + SWEEP_STEP;
        if (next > SWEEP_END) stop_all();
        else stepper_set_rate(next);
    }

    // Telemetry every 100 ms.
    if (now - last_log_ms >= LOG_PERIOD_MS) {
        last_log_ms = now;
        uint32_t rpm = tach_rpm_x100();
        int32_t  ma  = current_ma_x10();
        const char *sign = (ma < 0) ? "-" : "";
        if (ma < 0) ma = -ma;
        out("%lu,%lu,%lu.%02lu,%s%ld.%ld\r\n",
            (unsigned long)now, (unsigned long)stepper_get_rate(),
            (unsigned long)(rpm / 100), (unsigned long)(rpm % 100),
            sign, (long)(ma / 10), (long)(ma % 10));
    }
}
