# STM32 Moving Head Light Controller

This graduation project controls the pan and tilt of a moving head light for a multipurpose hall. An STM32F103C8 drives two stepper motors, and a 128 × 64 OLED shows the selected preset, run state, estimated angles, and commanded speeds. The project brings together the controller firmware, the Proteus simulation, the Siemens NX mechanism, and the original thesis.

[Watch the Proteus demo (MP4)](docs/demo.mp4)

![Proteus schematic showing two stepper axes, the OLED status screen, and four control buttons](docs/proteus-preview.png)

## Run the simulation

1. Open [MovingHeadLight.pdsprj](Proteus/MovingHeadLight.pdsprj) in a compatible Proteus 8 release. The project was saved with Proteus 8.15.
2. Keep `Proteus/` and `code/` next to each other so U1 can find the [bundled firmware HEX](code/Project/Objects/STM32F103C8T6_OLED_DS18B20_BEEP.hex). If Proteus prompts for a file, open the STM32 properties and select that file under **Program File**.
3. Start the simulation and wait for the OLED to show Standby and Stopped. Press **Mode** to select Meeting, then **Start/Stop** to begin moving. Use **Speed +** and **Speed -** to adjust both axes.
4. While running, switch to Show to observe both axes return to zero and begin the next sweep. Press **Start/Stop** again to stop movement.

## Motion presets

Pan is the horizontal axis and tilt is the vertical axis. Each axis has a timer-driven half-step sequence. The firmware tracks position by counting steps from the software zero at startup. It uses the resulting position estimate and active speed to update the OLED.

| Preset | Pan and tilt motion | Base speeds (pan / tilt) |
| --- | --- | --- |
| Standby | Startup preset. Selecting it stops both axes. | 0 / 0 °/s |
| Meeting | Sweeps pan from 0° to 180° and tilt from 0° to 90°, then reverses. Both axes dwell for two seconds at `(60°, 30°)` and `(120°, 60°)` in each direction. | 5 / 3 °/s |
| Show | Returns to `(0°, 0°)`, then alternates a fast and a medium round trip between `(0°, 0°)` and `(90°, 90°)`. Each leg starts after both axes finish the preceding leg. | Fast 20 / 15 °/s, medium 10 / 8 °/s |
| Training | Repeats a sweep between `(0°, 0°)` and `(180°, 90°)`. | 8 / 5 °/s |

Near `00:52` in the demo, tilt reaches zero first and its displayed speed drops to zero. The Show preset waits for pan to finish returning before commanding the next move on both axes.

## Controller connections

| Function | STM32 pins or peripheral |
| --- | --- |
| Pan stepper phases | PA1, PA2, PA3, PA4 · TIM2 |
| Tilt stepper phases | PA5, PA6, PA7, PA11 · TIM3 |
| SSD1306-compatible OLED | PB10 (SCL), PB11 (SDA) |
| Start / stop | PB1 |
| Preset selection | PB2 · Standby → Meeting → Show → Training → Standby |
| Speed up / down | PB3 / PB4 · 10 percentage points per press, from 50% to 200%, with a default of 100% |

## Build the firmware

1. Open the [Keil µVision project](code/Project/STM32F103C8T6_OLED_DS18B20_BEEP.uvprojx) in Keil MDK 5.
2. Use **Target 1** for `STM32F103C8`. The project selects Arm Compiler 5.06 update 5 and the Keil STM32F1xx device family pack version 2.2.0.
3. Build the target. Keil writes the Intel HEX file into `code/Project/Objects/`, where the simulation can find it on the next run.

[main.c](code/User/main.c) implements the motion presets and OLED updates. [stm32f10x_it.c](code/User/stm32f10x_it.c) handles step generation, angle conversion, and the timer interrupts. [KEY.c](code/App/key/KEY.c) handles the active-low buttons and software debounce. The project uses the supplied STM32F10x Standard Peripheral Library and CMSIS sources with their existing notices.

## Mechanical design and thesis

Open [zhuangpei.prt](cad/zhuangpei.prt) in Siemens NX with the other `.prt` files in the same directory. If NX asks where to look for components, set the assembly load method to use the assembly folder. The native mechanism files contain the fixture, base, gears, shaft, and motor. The optional [motion setup](cad/zhuangpei/motion_1.sim) was saved in NX 8.

- [Original thesis in Chinese (Word)](docs/thesis.docx)
- [Transmission illustration from the thesis](docs/transmission-illustration.jpeg)
- [Firmware acceptance guide in Chinese (PDF)](docs/firmware-acceptance-guide.pdf)

## Implementation notes

The thesis discusses DMX512 and contains a HAL-style appendix. The supplied Proteus design drives the motor coils through ULN2803 arrays, and the checked-in firmware uses the STM32F10x Standard Peripheral Library. The simulation is the reference for the wiring and controls documented above.

The thesis reports physical measurements. The bundled demo shows the Proteus model, including mode changes, speed adjustments, and the return to zero. For a hardware build, start from a known mechanical reference and verify the supply rails and travel limits. In the supplied Proteus file, the net labeled `3.3V` is bound to the 5 V `VCC/VDD` rail in **Design → Configure Power Rails**. Verify that assignment against the supply requirements of the actual MCU and display.
