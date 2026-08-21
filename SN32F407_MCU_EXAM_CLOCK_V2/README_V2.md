# SN32F407 MCU EXAM CLOCK - V2

This V2 is based on the user's uploaded SN32F407_EVK project and follows the supplied **ĐỀ THI MCU 2026**.

## Implemented requirements

1. Normal display `HH.MM`, starts `00.00`, hours 00..23, minutes 00..59.
2. SW3: Normal -> Set Hour -> Set Minute -> Normal. Selected HH/MM blinks 0.5s ON / 0.5s OFF.
3. SW16: Normal -> Alarm Hour -> Alarm Minute -> save to EEPROM -> Normal.
4. SW6 increments hour/minute with wrap-around.
5. SW10 decrements hour/minute with wrap-around.
6. Buzzer:
   - key press beep 0.3s;
   - alarm 5s with 0.5s ON / 0.5s OFF;
   - timeout exit beep 0.3s.
   - Buzzer is driven by CT16B0 PWM0 on P3.0.
7. D6 (P3.8, active LOW) blinks only in alarm setup modes.
8. EEPROM stores alarm HH, MM, SS=0 and a signature byte.
9. 30s inactivity timeout exits any setup mode.

## Timing architecture

- SysTick interrupt: 1 ms.
- SysTick ISR also multiplexes the four 7SEG COM lines.
- Main loop uses the interrupt millisecond counter for 1s clock, 500ms blink, 300ms beep and 30s timeout.
- CT16B0 PWM0: approximately 2 kHz buzzer carrier on P3.0.

## EEPROM / I2C

The supplied source package did not contain an EEPROM driver. The board's free SN32F407 I2C0-capable pins P0.10/P0.11 are used as a software-I2C bus:

- P0.10 = SCL
- P0.11 = SDA
- 7-bit EEPROM address = 0x50
- address 0 = alarm hour
- address 1 = alarm minute
- address 2 = alarm second (written as 0)
- address 3 = signature 0xA5

The bus is released HIGH (open-drain style) and driven LOW, so the board's I2C pull-ups are required.

## Important

The exact EEPROM routing is not documented in the uploaded source tree. This V2 uses P0.10/P0.11 because P0.0..P0.7 are already occupied by the 7SEG and the supplied PFPA lists P0.10/P0.11 as I2C0 alternatives. If your physical board revision routes EEPROM elsewhere, change the two pin masks in `User/Driver/EEPROM.c`.

## Keil build

Open:

`mcu_clock.uvprojx`

Then press **F7 / Rebuild** first. The expected output file is:

`Objects\\SN32F407_MCU_EXAM_CLOCK_V2.axf`

Only after a successful build (`0 Error(s)`) should you use Download/Flash.

## Test flow for the exam

1. Reset board -> `00.00`.
2. Wait/observe minute increment.
3. SW3 -> HH blinks; SW6/SW10 change hour.
4. SW3 -> MM blinks; SW6/SW10 change minute.
5. SW3 -> Normal.
6. SW16 -> alarm HH blinks + D6 blinks.
7. SW16 -> alarm MM blinks + D6 blinks.
8. SW6/SW10 set alarm.
9. SW16 -> EEPROM write and return Normal.
10. Wait until alarm time -> buzzer 5s, 0.5s ON/OFF.
11. Enter any setup mode and do nothing for 30s -> return Normal + 0.3s beep.
12. Power-cycle -> alarm HH/MM are restored from EEPROM.
