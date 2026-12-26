# STM32 Motor Test Bench

A Nucleo-F401RE drives a 28BYJ-48 stepper motor and an SG90 servo. It measures the stepper's real speed with a laser tachometer and its current through a 1 Ω shunt resistor, and streams everything as CSV to Python to plot speed and current against step rate up to stall.

<!-- photo:start -->
![Laser tachometer: printed stand, slotted disc on the stepper shaft, laser above, servo beside it](docs/img/bench-tach.jpg)
<!-- photo:end -->

<!-- results:start -->
## Results

| Metric | Result | How it was measured |
|---|---|---|
| Stepper stall point | 11 RPM | step rate raised until the motor stalled (RPM = 60 × rate / 4096, so ≈ 750 half-steps/s) |
| Current resolution | 0.8 mA per ADC count | 12-bit ADC across the 1 Ω shunt: 3.3 V / 4096 / 1 Ω |
| Servo pulses | 1.0 to 2.0 ms, 20 ms period | logic analyzer on the servo signal |
<!-- results:end -->

## How it works

```
TIM2 update IRQ --> stepper.c --> PA10/PB3/PB5/PB4 --> ULN2003 --> 28BYJ-48 --> slotted disc
                                                                                   | laser beam
TIM4 CH1 input capture (PB6) <-- tach.c <-------------------------- laser receiver <+
ADC1 IN0 (PA0) + circular DMA <-- current.c <-- 1 Ω low-side shunt in the driver's ground return
TIM3 CH1 PWM (PA6) <-- servo.c --> SG90
                         app.c --> USART2 115200 CSV: t_ms,step_rate,rpm,current_ma --> tools/log.py, plot.py
```

- **Stepper** (`stepper.c`). TIM2 counts at 1 MHz. Each update interrupt writes the next of 8 half-step coil patterns, and the auto-reload sets the rate: ARR = 1,000,000 / rate − 1. The coils are written through BSRR, so set and clear happen in one atomic write and an interrupt can't corrupt a read-modify-write. The coils are switched off when stopped, because an idle stepper still draws current and heats up. About 4096 half-steps make one output-shaft turn.
- **Tachometer** (`tach.c`). A printed 4-slot disc breaks the laser beam. TIM4 timestamps each edge at 1 MHz. TIM4 is 16-bit and wraps every 65.5 ms, but near stall the slots are over a second apart, so overflows are counted in software to make a 32-bit timestamp. An edge that lands just after a wrap, while the overflow is still pending, is detected and counted correctly. RPM comes from the sum of the last 4 periods (one full turn), which cancels spacing errors between the printed slots. Gaps under 2 ms are treated as beam flicker at a slot edge and ignored. No edge for 8 s means the shaft has stopped (slots are 1024/rate seconds apart, so a shorter timeout would read 0 RPM at slow rates).
- **Current** (`current.c`). The 1 Ω shunt sits in the driver's ground return, so the ADC reads I × 1 Ω directly. The ADC converts nonstop into a 256-sample circular DMA buffer, and each half is averaged while DMA fills the other, with no CPU work per sample. `z` zeroes the offset with the motor stopped. The maths is all integer, because newlib-nano has no float printf.
- **Servo** (`servo.c`). TIM3 at 1 MHz with ARR 19,999 gives a 20 ms period, and CCR1 is the pulse width in µs, clamped to 1000–2000. Preload means a new width starts at the next period, never mid-pulse.
- **App** (`app.c`). Commands come in over USART2 (interrupt receive), and a CSV line goes out every 100 ms. The sweep starts at 500 half-steps/s and adds 50 every 15 s until 1200. Each step is long because RPM is measured over one full turn, which takes 8.2 s at 500 half-steps/s.

| Command | Does |
|---|---|
| `r500` | step rate 500 half-steps/s |
| `s` | stop the stepper (coils off) |
| `v1500` | servo pulse 1500 µs |
| `w` | start the sweep to stall (or press the blue button) |
| `x` | stop the sweep and the motor |
| `z` | zero the current reading (motor stopped) |
| `n` | ADC noise test: raw vs 16-sample averages |
| `h` | help |

## Hardware

- Nucleo-F401RE
- 28BYJ-48 stepper + ULN2003 driver board
- SG90 servo
- KY-008 laser + laser receiver module
- 1 Ω resistor (shunt)
- Elegoo breadboard power board (5 V for the motor, servo and laser, never from the Nucleo)
- breadboard, jumper wires
- 3D-printed stand and slotted disc

### Wiring

| From | To | Purpose |
|---|---|---|
| power board 5 V | driver +, servo red, laser + | motor, servo and laser power |
| driver − | 1 Ω resistor, then power board − | motor current flows through the resistor |
| driver − side of the resistor | Nucleo PA0 (A0) | current measurement |
| power board − | Nucleo GND | common ground |
| Nucleo PA10, PB3, PB5, PB4 (D2 to D5) | driver IN1 to IN4 | stepper control |
| Nucleo PA6 (D12) | servo signal | servo pulses |
| laser receiver OUT | Nucleo PB6 (D10) | tachometer pulses |
| laser receiver VCC / GND | Nucleo 3V3 / GND | power |

### STM32CubeMX settings

| Peripheral | Settings |
|---|---|
| TIM2 (stepper) | prescaler 83, period 9999, preload on, interrupt on |
| TIM3 (servo, PA6) | channel 1 PWM, prescaler 83, period 19999, pulse 1500, preload on |
| TIM4 (tachometer, PB6) | channel 1 input capture, prescaler 83, period 65535, rising edge, filter 15, interrupt on |
| ADC1 (current, PA0) | IN0, 12-bit, clock ÷ 4, continuous, 480-cycle sampling, circular DMA, half-word |
| USART2 (to PC) | 115200 baud, interrupt on |
| PA10, PB3, PB4, PB5 | outputs |

## Build and run

**Firmware.**
1. Create a Nucleo-F401RE project in STM32CubeIDE and apply the CubeMX settings above.
2. Add `firmware/Core/Inc` and `firmware/Core/Src` to the project's `Core/`.
3. In `main.c`, call `app_init()` before the `while (1)` loop and `app_loop()` inside it.
4. Build and flash over the ST-LINK. Open the ST-LINK COM port at 115200 baud (PuTTY) to see the CSV and type commands.

**Python** (`pip install pyserial pandas matplotlib`):

```
python tools/log.py COM5 --sweep        # zero the current, run the sweep, save data/run_<time>.csv
python tools/plot.py data/run_<time>.csv  # measured vs commanded RPM + current, stall marked
```

`plot.py` uses the last 4 s of each 15 s step, once a full turn at the new rate has been measured. It marks the stall at the first rate where the measured RPM falls below 95 % of commanded, and prints the stall point, the tracking error below stall and the current range.

## Verification

1. Boot: the CSV header and lines stream on USART2.
2. Servo: `v1000` / `v2000` on the logic analyzer give 1.0 and 2.0 ms pulses with a 20 ms period.
3. Stepper and tach: `r` at a few rates, and the measured RPM matches 60 × rate / 4096.
4. Current: `z` with the motor stopped, then the reading rises with the step rate.
5. Sweep with `w` (or the blue button) until the measured RPM drops away from commanded: stall.

## Photos

### Laser tachometer

![Printed stand with the slotted disc, laser above, servo beside it](docs/img/bench-tach.jpg)

### Full bench

![Nucleo, stepper driver, shunt resistor and power board wired together](docs/img/bench-full.jpg)

## Repo layout

```
firmware/Core/  bench.h (module API), servo, stepper, tach, current, app (commands, CSV, sweep)
tools/          log.py (serial -> CSV, runs the sweep), plot.py (RPM + current vs step rate)
data/           sweep CSVs from log.py
docs/img/       photos
```
