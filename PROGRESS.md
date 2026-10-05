> **Archived on 2026-10-04.** The Obsidian vault AIOS (`~/AIOS/03 Projects/Peltier Temperature Controller/`, start at `00 Overview/(C) Peltier Controller Hub.md`) is now the only place project notes are kept. This file stays as it was on that date for reference; don't update it.

# Progress Log: Closed-Loop Peltier Temperature Controller

The plan, BOM and stage checklists are in [PLAN.md](PLAN.md). This file records **what was actually done**, including what went wrong, why decisions were made, and what's next. Newest status is at the top; log entries are in chronological order below it.

---

## Current Status

| Stage | Description | Status |
|---|---|---|
| 0 | Toolchain | ✅ Done (macOS: VS Code + STM32CubeCLT) |
| 1 | Soldering practice | ⏸️ Skipped for now by choice: DRV8871 / INA219 headers not yet soldered. Must be done before Stage 4. |
| 2 | Nucleo bring-up / LED blink | ✅ Done |
| 3 | DS18B20 + UART | ✅ Done (3f partial: accuracy vs ice water skipped, long run 294 reads / 0 errors) |
| 4 | Power stage, open loop | ⏭️ **Next** (needs soldered headers on DRV8871 + INA219) |
| 5 | Closed-loop PID | ⏳ Not started |
| 6 | PCB (JLCPCB) | ⏳ Not started |
| 7 | Documentation / portfolio | 🔄 Ongoing (this log) |

**Board state right now:** the Nucleo runs the Stage 3 firmware and prints the DS18B20 temperature once a second over the ST-LINK serial port.

### Before Stage 4: readiness checklist
**Blocking: hardware**
- [ ] Soldering practice on scrap, then solder the headers on the DRV8871 and INA219. Continuity-check every joint and check for bridges between neighbouring pins.
- [ ] Find the R_ILIM value on the DRV8871 breakout (current limit ≈ 64 ÷ R_ILIM in kΩ, in amps; 30 kΩ ≈ 2.1 A).
- [ ] Measure the 12 V SMPS output unloaded, and confirm the barrel-jack polarity.
- [ ] Confirm the CPU fan runs on 12 V by itself.
- [ ] Have the power-path parts: 470 µF ≥ 25 V + 100 nF capacitors, 3 A fuse + holder, screw terminals/Wago, 18–20 AWG wire, barrel-jack adapter.
- [ ] Have the thermal-stack parts: thermal paste, M3 screws or a clamp, insulation foam.
- [ ] Recommended: a second DS18B20 to watch the DRV8871's temperature (about 2.3 W at 2 A).

**Learn first (LEARN.html)**
- [ ] P1 pull-ups, then Experiment 0. I²C in Stage 4a uses pull-ups too.
- [ ] P2 hex and two's complement. The INA219's shunt-voltage register is two's complement.
- [ ] P3 MOSFETs, then Experiment 7 (DRV8871 heat on paper).
- [ ] Answer Q5 (capacitors and diodes).
- [ ] Skim the datasheets: DRV8871 (pinout, IN1/IN2 table, current limit, thermal), INA219 (pinout, register map), TEC1-12703 (max ratings).

**Optional Stage 3 loose ends**
- [ ] Ice-water accuracy test (≈ 0 °C).
- [ ] Longer stability run (1,000 reads).
- [ ] Experiment 6: make the firmware tell "no pull-up" apart from "no sensor".

### Open questions
- Which R_ILIM is fitted on the DRV8871 breakout? This sets the current limit.

---

## Log

### Entry template
```
### YYYY-MM-DD: <short title>
**Stage:** N
**Goal:**
**What I did:**
**What went wrong / how I debugged it:**
**Result / evidence:** (photos, logic-analyzer captures, plots, register readbacks)
**Decisions + why:**
**Next:**
```

---

### ~July 2026: Project pivot: servomotor → Peltier
**Stage:** Planning
**What happened:** The original project was a closed-loop DC servomotor using a JGB37-520 geared motor with a quadrature encoder. The motor couldn't be sourced.
**Decision + why:** Switched to a Peltier temperature controller that keeps the same architecture (sensor → PID on STM32 → PWM → H-bridge → actuator). Temperature changes slowly (seconds), so the full loop can be debugged at home with a logic analyzer and serial output, without an oscilloscope.
**Result:** The hardware stack was chosen (NUCLEO-G491RE, TEC1-12703, DRV8871, DS18B20, INA219, Al block, CPU cooler, 12 V 3 A SMPS). The full BOM was bought for about ₹6,800 of a ₹15,000 budget.

### Before September 2026 (exact date to fill in): First LED blink on Windows / STM32CubeIDE
**Stage:** 2
**What I did:** Flashed an LED blink to the Nucleo from STM32CubeIDE on Windows, which validated the toolchain end to end.
**What went wrong / how I debugged it:**
- CubeIDE's new-project wizard didn't generate a `.ioc` file.
- G4 example code uses different LED pin macros than the F4 tutorials I was following.
- Windows needed the ST-LINK driver (STSW-LINK009) before the board was recognised.
**Result:** LED blinked. Stage 2 was complete on Windows.

### 2026-09-27: Toolchain on macOS + bare-metal LED blink from VS Code
**Stage:** 0 and 2 (redone on a new setup)
**Goal:** Program the Nucleo from VS Code on the Mac using the official STM32Cube for VS Code extension, and blink LD2.

**What I did:**
1. Checked the installed tools:
   - STM32CubeCLT 1.22.0 in `/opt/ST/STM32CubeCLT_1.22.0` (arm-none-eabi-gcc, CMake, Ninja, STM32CubeProgrammer CLI, ST-LINK GDB server)
   - ST-LINK server at `/usr/local/bin/stlink-server`
   - STM32CubeMX 6.18.0
   - VS Code extension `stm32-vscode-extension` 3.10.0
2. Created the project `LED_BLINK` with the extension's *Create project* wizard (board preset: NUCLEO-G491RE).
3. Found that the wizard produces a **bare CMake skeleton**: `Src/main.c` with an empty loop, a startup file, a linker script, and **no HAL and no `.ioc`**.
4. Wrote the blink with **bare-metal register access** instead of HAL:
   - Enabled the GPIOA clock: `RCC_AHB2ENR` (0x4002104C) bit 0
   - Set PA5 as an output: `GPIOA_MODER` (0x48000000) bits [11:10] = 01
   - Toggled PA5: `GPIOA_ODR` (0x48000014) bit 5
   - Built a 1 ms delay from **SysTick**: reload = 16000 − 1 (the MCU runs on the 16 MHz HSI after reset), core clock, polling COUNTFLAG (CSR bit 16)
5. Built from the terminal with `cmake --preset Debug` and `cmake --build --preset Debug`, which produces `build/Debug/LED_BLINK.elf`.
6. Flashed with `STM32_Programmer_CLI -c port=SWD -w build/Debug/LED_BLINK.elf -v -rst`.
   - Probe detected: ST-LINK V3 (FW V3J17M10), target STM32G491xx.
7. Tried the delays **500 ms**, then **200 ms**. Finally flashed an **LED-off** version (PA5 driven low, idle loop).

**What went wrong / how I debugged it:**
- My first request said a "100 second" delay. That was a slip for milliseconds, and I clarified it before building.
- I expected CubeMX-style code (`Core/Src`, HAL), but the VS Code wizard uses a top-level `Src/` with no HAL. I switched to direct register access, which turned out to be a good way to learn the RCC → GPIO → SysTick chain.
- STM32CubeMX couldn't be scripted headless on macOS (`-h` opened the GUI), so pin setup through CubeMX is left for later if it's needed.
- Removing the blink loop left a harmless compiler warning: `delay_ms defined but not used`.

**Result / evidence:**
- `Download verified successfully` from CubeProgrammer after each flash
- Register readback over SWD in hot-plug mode (`-r32 0x48000014 1`) showed **GPIOA_ODR = 0x00000000**, confirming PA5 is low and the LED is off

**Decisions + why:**
- Build and flash from the terminal (CMake + CubeProgrammer CLI), which makes every step repeatable and easy to log.
- Bare-metal vs HAL for the next stages is **still open** (PLAN.md §5).

**Next:** Stage 3a, UART "hello" over the ST-LINK virtual COM port.

### 2026-09-27: Status check + firmware-style decision
**Stage:** Planning
**Status:** All BOM hardware has arrived. The DRV8871 and INA219 headers are **not soldered yet**, so Stage 1 is still open.
**Decision:** Stay **bare-metal** (direct register access, no HAL).
**Why:**
- The project already builds and flashes this way, and the VS Code skeleton has no HAL or `.ioc`, so switching would mean regenerating everything in CubeMX.
- It matches the project rule of bit-banging 1-Wire myself, and it shows register-level understanding (clock tree, GPIO, timers, UART, I²C) in the portfolio instead of "I called HAL_UART_Transmit".
- Each peripheral needed is small: UART TX, one timer, PWM on two channels, I²C for a single chip. Every one can be checked against the reference manual (RM0440) and the logic analyzer.
- Planned refinement: replace the hand-typed register addresses with ST's official CMSIS device header (`stm32g4xx.h`), which gives names like `GPIOA->ODR`. It's still bare-metal but less error-prone.
**Fallback:** if I²C (INA219) becomes a time sink in Stage 4, use the HAL or LL driver for that one peripheral and log the reason.

### 2026-09-27: Created LEARN.md (study notes)
**Why:** to understand each step instead of only following instructions, and to have notes I can reuse in future projects.
**Content so far:** toolchain, reset sequence, memory-mapped I/O, bit manipulation, clock gating, GPIO, SysTick, SWD register verification, bare-metal vs HAL, engineering habits, previews of Stages 3–6, reading list and glossary. It will be expanded at every stage.

### 2026-09-27: Stage 3a–3b: UART and microsecond timer
**Stage:** 3
**Goal:** print text to the Mac, and get accurate microsecond delays for 1-Wire.

**What I did:**
1. **3a UART.** Enabled LPUART1 (RCC_APB1ENR2 bit 0), put PA2/PA3 in alternate-function mode (AF12), and set BRR = 256 × 16 MHz / 115200 = 35556 (0x8AE4). The Mac sees the ST-LINK as `/dev/cu.usbmodem11203`.
2. **3b Timer.** TIM6 with prescaler 15 counts at 1 MHz, so `delay_us()` compares the counter with its start value, masked to 16 bits so it survives wrap-around.
3. Split the code into `uart.c`, `timing.c`, `onewire.c`, with all register addresses in `Inc/regs.h`, and added the new files to `cmake/files.cmake`.

**Result / evidence:**
- Serial output: `hello` printed once a second. Register read-back over SWD matched: LPUART1_CR1 = 0x9 (TE, UE), BRR = 0x8AE4, MODER PA2/PA3 = 10, AFRL = 0xCC00.
- Timing self-test: 1000 × `delay_us(1000)` = **16,049,353** CPU cycles against an ideal 16,000,000, so **0.3 % slow**. The extra is loop overhead, which is fine for 1-Wire (its timing windows are tens of µs wide).

**What went wrong / how I debugged it:**
- My first serial capture was empty. I checked the chip's registers over SWD (all correct), so the fault was on the Mac side: `stty` + `cat` didn't configure the port properly. A short Python script that sets raw mode on the port worked.
- **A false "sensor found".** With nothing wired, the firmware reported a DS18B20 at 0.0000 °C. Two causes: (1) a floating input pin read low, which looked like a presence pulse, and (2) an all-zero ROM and an all-zero scratchpad both have a CRC of 0, so they pass the check. Fixes: `ow_reset()` now requires the idle bus to read high (pull-up present) before it sends the reset pulse, and the ROM must also have family code 0x28.
- **Lesson:** a passing check isn't proof unless the check can fail. Always test the "nothing connected" case.

**Decisions + why:**
- LPUART1 (not USART2) because that is what the ST-LINK VCP is wired to on this board.
- Temperature is printed as fixed-point integers (raw × 625 = units of 0.0001 °C) to avoid floating-point and printf.

**Next:** wire the DS18B20 for 3c–3e.

### 2026-09-27: Stage 3c debugging: first wiring attempt, no presence pulse
**Stage:** 3c
**Symptom:** firmware keeps printing "no DS18B20 found" after the breadboard was wired.
**What I checked (over SWD, without touching the wiring):**
- GPIOA_MODER shows PA10 as output and OTYPER bit 10 = 1 (open-drain), so the firmware side is configured correctly.
- GPIOA_IDR bit 10 reads **0** while the pin is released, so the external pull-up is not pulling the line high.
- Temporarily enabling PA10's *internal* pull-up made IDR bit 10 read **1**, so the line is **floating, not shorted to ground**.
**Conclusion:** the fault is in the wiring: D2 is not reaching PA10, or the 4.7 kΩ resistor is not connecting the data line to 3V3, or 3V3 is not wired to the pull-up.
**Mistake to remember:** while testing I first wrote the pull-up bit for the wrong pin (0x100 = PA4 instead of 0x100000 = PA10) and dropped a bit of the reset value 0x64000000. Always compute the bit position first (pull-up field for pin n = bits [2n+1:2n]), and read the register before overwriting it. The register was restored.
**Next:** check the connections with a multimeter (DQ node to GND should read about 3.3 V).

### 2026-09-27: Stage 3c: pull-up circuit fixed, probe not yet inserted
**Debugging steps (each halved the search space):**
1. A jumper straight from Nucleo D2 to 3V3 made PA10 read high, so D2 = PA10 and the 3V3 pin are correct.
2. The first breadboard build still read low even with a plain wire in place of the resistor, so a wire was not making contact.
3. After rebuilding with the breadboard's printed column numbers (same number, holes a–e are joined), PA10 read **high**, so the 4.7 kΩ pull-up circuit works.
4. A temporary line-trace firmware showed the line stays high for 600 µs after the reset pulse: no device pulling it low. That was because **the probe had not been plugged in yet**.
**Lesson:** binary-search a fault (Nucleo side, then breadboard side, then the device), and read the hardware state (IDR) instead of guessing. Also, check first that every part is actually in place.
**Next:** insert the probe (red to 3V3 column, black to GND column, yellow/white to data column) and re-run.

### 2026-09-27: Stage 3c–3e complete: DS18B20 reads temperature
**Result / evidence (serial output):**
```
timing: 1000 x delay_us(1000) = 16049353 cycles (ideal 16000000)
ROM: 123CE1E3809ACA28 CRC ok, family 0x28 = DS18B20
T = 24.9375 C   (ok 1, crc errors 0)
T = 24.8750 C   (ok 3, crc errors 0)
```
- The ROM is printed most significant byte first: `12` is the CRC, `28` (last) is the family code. The 6 bytes between are this probe's serial number.
- Room temperature reads about 24.9 °C, and the value steps in 0.0625 °C units (24.8750 → 24.9375), as the 12-bit format predicts.
- 8 reads, 0 CRC errors so far.
**Next:** 3f: warm the probe with fingers (value should rise), ice-water test (should read close to 0 °C), then a long run with zero CRC errors.

### 2026-09-27: Stage 3f validation and Stage 3 wrap-up
**What I did:**
- **Direction test:** cooled the probe with an ice pack. Reading fell smoothly from 24.9 °C to about 3 °C, and rose again to 25.25 °C after the pack was removed.
- **Stability run:** reset the board (counters to zero) and logged 5 minutes over the serial port.

**Result / evidence:**
- **294 consecutive reads, 0 CRC errors.** The largest change between two consecutive reads was 0.125 °C, so there were no glitches or jumps.
- The temperature went from 17.06 °C (probe warming after the pack was removed) to 25.25 °C (room).

**Things that went wrong / honest limits:**
- **A loose probe wire** caused a burst of failed reads earlier (the counter reached 66 errors). It appeared when the cable was handled. A CRC error means the read is rejected, not shown as a temperature, so the check did its job. The lesson for the PCB stage: bare wires in a breadboard are unreliable, so use a screw terminal or a header for the probe.
- The first 26 lines of the stability log came from before the reset, with old counters. I identified them by the counter restarting, and excluded them from the statistics above.
- **Accuracy was not verified** against a known reference (ice water at 0 °C). The sensor's datasheet accuracy is ±0.5 °C, but I have not measured this unit. The ice-pack test only shows it responds correctly.
- The run was 294 reads, not the 1,000 planned in PLAN.md (about 17 minutes).

**Decision:** Stage 3 is closed. The accuracy test can be done any time later, since it needs only ice water and the same code.
**Next:** Stage 4 needs the DRV8871 and INA219 headers soldered, so soldering practice comes first.

### 2026-09-28: HTML learning hub (LEARN.html)
**Goal:** turn LEARN.md into a personalised, project-driven learning resource instead of a plain list of notes.
**What I did:**
- Created `LEARN.html`, a single self-contained page (no external dependencies, works offline, light/dark mode). It is also published as a private artifact: https://claude.ai/artifact/Y1xGEmS7EMfAMHLNMhk53Z
- Structure: project overview with a built-vs-planned architecture diagram, an evidence-based knowledge assessment, a learning roadmap and project→knowledge map, 13 concept modules (Why → What → How → Project connection → Implementation → Debugging → Verification), the two Stage 3 bugs written up as debugging case studies, 5 hands-on experiments, 4 calibration questions, glossary, and a Stage 4+ preview.
- Added §16 to LEARN.md (knowledge status, open questions, debugging lessons) so the Markdown stays the source of truth.
**Decision + why:** knowledge statuses are set conservatively. Most of Stages 0–3 was done with step-by-step guidance, so there is little evidence yet of independent mastery. Foundations such as C, hex and basic circuits are marked "unverified" and asked about directly, instead of guessed.
**Next:** answer the four calibration questions in LEARN.md §16; then soldering practice → Stage 4.

### 2026-09-28: Calibration answers and prerequisite modules
**What I said:** I know the basics of C pointers, structs and bitwise operators but haven't mastered them. I can convert binary and hex to and from decimal, nothing beyond that. I know Ohm's law. Pull-up resistors haven't been covered in class. I don't know how a MOSFET works as a switch.
**What changed:**
- Statuses updated in LEARN.md §16 and LEARN.html §2: C 🟡, hex conversion 🟢, Ohm's law 🟢, pull-ups 🟠, MOSFETs 🔴 (a prerequisite for Stage 4).
- New prerequisite modules (LEARN.md §17, LEARN.html §4A), in study order: **P1 pull-up resistors** (already in the circuit, so top priority), **P2 hex as bit patterns and two's complement** (the temperature decode already depends on it), **P3 the MOSFET as a switch** (before Stage 4).
- New experiments: 0 (measure the pull-up with Ohm's law), 6 (firmware: tell "no pull-up" apart from "no sensor"), 7 (DRV8871 heat on paper), 8 (a first MOSFET switch with an LED at 5 V).
- Fixed the boot-sequence diagram's arrows in LEARN.html, which pointed sideways.
**Found while writing P3:**
- **The DRV8871 will run hot.** At 2 A its typical R_DS(on) of 0.565 Ω dissipates about 2.3 W, so I added it to PLAN.md's risks.
- **Fan MOSFET correction.** The IRLZ44N listed for the optional fan switch is only specified down to V_GS = 4 V, which is marginal from a 3.3 V pin. I corrected the BOM entry in PLAN.md.
**Next:** answer Q5 (capacitors and diodes); study P1 and do Experiment 0; soldering practice → Stage 4.

### 2026-10-04: Obsidian project notes (KJ OS vault)
**What I did:** recorded the whole project so far as about 98 linked notes in `~/Downloads/KJ OS Template/03 Projects/Peltier Temperature Controller/`, following the vault's project template. The notes cover hub notes, stages, hardware, firmware, concepts, circuit fundamentals, debug logs, decisions and experiments. Turned on Graph and Backlinks, coloured the graph by folder, and added the project to the vault's root CLAUDE.md.
**New content:** circuit-fundamentals notes tied to this build (LEARN.md §18). Two findings from them:
- At 2 A only ≈ 10.7 V reaches the Peltier (KVL / Thevenin).
- PWM at duty D makes 1/D times the Joule heat of smooth DC for the same average current.
**Design refinement:** the fan branches off after the 3 A fuse but before the INA219 shunt, so the fuse protects everything and the INA219 measures the driver current only.
**Correction:** I'm in 2nd year, 3rd semester (not 1st year); fixed in PLAN.md.
**Open:** Q5 (capacitors/diodes), Q6 (network analysis covered in class?).

### 2026-10-04: Q5 and Q6 answered
- **Q6:** I learned nodal analysis, mesh analysis and Thevenin's theorem in class → 🟢. KCL/KVL and dividers come with them.
- **Q5:** capacitors/RC and diodes were covered in class, but I'll need revision when I use them → 🟡. I asked for full revision notes.
- **Done:**
  - Wrote revision notes for RC circuits/capacitors and for diodes in the Obsidian vault, each tied to this build.
  - The RC note includes the pull-up rise-time maths. 4.7 kΩ crosses V_IH in ≈ 5.7 µs on a 1 nF bus, inside the 9 µs read window. The ~40 kΩ internal pull-up needs ≈ 48 µs, so it fails on a long cable but can pass on a short one.
  - Updated statuses in the vault, LEARN.md (§16, §18) and LEARN.html (§2, §8, P1).
