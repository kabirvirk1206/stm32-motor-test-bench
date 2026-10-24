# stm32-actuator-bench

A Nucleo-F401RE drives a stepper and a servo, measures the stepper's real speed with a laser tachometer and its current with a shunt, and plots both against commanded step rate up to stall. Every peripheral is set up at register level from RM0368.

<!-- photo:start -->
<!-- photo:end -->

<!-- results:start -->
<!-- results:end -->

## How it works

- **Servo on TIM3.** 84 MHz timer clock, prescaled to 1 MHz, 20,000-tick period for 50 Hz. Pulse width 1,000–2,000 ticks sets the angle.
- **Stepper on a timer interrupt.** Each interrupt moves the 28BYJ-48 one step through the 8-step half-step sequence on 4 GPIOs via a ULN2003. The interrupt rate sets the speed (~4,096 half-steps per output turn).
- **Tachometer on TIM4 input capture.** A printed 4-slot disc breaks the KY-008 beam into a laser receiver. The timer stamps each edge; RPM = 60 / (N_slots × T_edge). The input filter cleans up noisy edges.
- **Current on the ADC with DMA.** A 1 Ω shunt in the motor supply's ground return, so I = V_shunt / 1 Ω. One ADC step is 3.3 V / 4096 ≈ 0.8 mV ≈ 0.8 mA.
- **Telemetry.** USART2 (the ST-LINK's virtual COM port) streams one CSV line per sample; Python plots RPM and current against step rate.

## Hardware

| Part | Notes |
|---|---|
| NUCLEO-F401RE | |
| 28BYJ-48 + ULN2003 board | stepper + driver |
| SG90 servo | TIM3 PWM |
| KY-008 laser + laser receiver module | tachometer beam |
| 1 Ω 1 W shunt | stepper supply ground return |
| 5 V 2 A adapter + barrel-jack adapter | motor supply, common ground with the Nucleo |
| Breadboard, jumpers, 2 × M3 × 10 + nuts, foam tape | |

PA4/PA5 aren't 5 V tolerant.

Printed in 9600 resin (`cad/`):
- tach module, 90 × 90 × 59 mm: stepper under a table on slotted tabs, laser arm above, receiver pedestal below
- tach disc, 40 mm, 4 slots, D-bore press fit on the shaft

## Build and run

Toolchain: STM32CubeMX + STM32CubeIDE, Python with matplotlib (or [SerialScope](https://github.com/kabirvirk1206/serialscope)).

1. Open `firmware/` in CubeIDE, build and flash over the ST-LINK.
2. Log the UART: `python tools/log.py COMx`
3. Plot a sweep: `python tools/plot.py data/<sweep>.csv`

## Verification

- Servo pulse width and period on the logic analyzer.
- Step-rate sweep from slow to stall, logging commanded rate, measured RPM and current.

## Photos and captures

<!-- bench photo, RPM + current vs step rate plot, servo pulse capture -->

## Repo layout

```
firmware/  CubeIDE project, register-level drivers
tools/     Python logging and plotting
data/      CSV sweeps
cad/       tach module + disc STL/STEP
docs/      photos and captures
```
