> **Archived on 2026-10-04.** The Obsidian vault AIOS (`~/AIOS/03 Projects/Peltier Temperature Controller/`, start at `00 Overview/(C) Peltier Controller Hub.md`) is now the only place project notes are kept. This file stays as it was on that date for reference; don't update it.

# Closed-Loop Peltier Temperature Controller: Project Plan

**Author:** Aniket Chowdhury (2nd-year ECE, 3rd semester, MSRIT Bangalore)
**Board:** STM32 NUCLEO-G491RE
**Started:** July 2026 (pivoted from a DC servomotor project)
**Progress log:** see [PROGRESS.md](PROGRESS.md)

---

## 1. Goal

Build a controller that holds an aluminium block at a chosen temperature, **heating or cooling**, using a Peltier module driven by an H-bridge and a PID loop on an STM32.

The project has two purposes:
1. **Learning:** do real embedded work (bare-metal peripherals, a bit-banged protocol, PWM power control, closed-loop control) and debug it at home with a multimeter, a logic analyzer and a serial log.
2. **Portfolio:** the result is for a German MS application. The design decisions, the debugging log and the measured data count as much as the working hardware.

### Why Peltier (the pivot)
The first plan was a closed-loop DC servomotor, but the JGB37-520 geared motor with encoder couldn't be sourced. The control architecture stays the same (sensor → PID on the STM32 → PWM → H-bridge → actuator). Temperature changes over seconds rather than milliseconds, so the whole loop can be watched with serial output and a logic analyzer, and no oscilloscope is needed.

### Guiding rules
- Work on **one subsystem at a time**, and validate it fully before adding the next.
- Build on a **breadboard before the PCB**.
- **Bit-bang 1-Wire by hand**, without a library, so the protocol is fully visible.
- **Log the reasoning and the debugging**, not just the outcomes (in PROGRESS.md).
- **Isolate the power side from the logic side**, with only a common ground between them.

---

## 2. System Blueprint

### 2.1 Block diagram

```
                 USB (laptop)                            12 V 3 A SMPS
                      │                                        │
                      ▼                                     [FUSE]
            ┌───────────────────┐                              │
            │  NUCLEO-G491RE    │                         ┌────┴─────┐
            │  (3.3 V logic)    │   I²C (PB8/PB9)         │ INA219   │  current/voltage
            │                   │◄───────────────────────►│ (shunt)  │  monitor, high side
            │                   │                         └────┬─────┘
            │  TIM1 PWM IN1/IN2 │────────────────────────►┌────┴─────┐
            │  (PA8 / PA9)      │                         │ DRV8871  │  H-bridge
            │                   │                         │ VM=12 V  │
            │  1-Wire DQ (PA10) │◄──────┐                 └──┬────┬──┘
            │                   │       │                 OUT1│    │OUT2
            │  VCP UART (PA2/3) │──► laptop serial         ┌──┴────┴──┐
            │  LD2 (PA5) status │       │                  │ TEC1-    │ Peltier
            └─────────┬─────────┘       │                  │ 12703    │
                      │                 │                  └──┬────┬──┘
                      │          ┌──────┴─────┐       cold/hot│    │hot/cold side
                      │          │ DS18B20    │  embedded  ┌──┴─┐ ┌┴──────────────┐
                      │          │ probe      │──────────► │ Al │ │ CPU heatsink  │
                      │          └────────────┘            │blk │ │ + fan (12 V)  │
                      │                                    └────┘ └───────────────┘
                     GND ═══════════ single common-ground point ═════════ 12 V GND
```

### 2.2 How the loop works

1. The **DS18B20** measures the block temperature (0.0625 °C resolution at 12 bits, about 750 ms per conversion).
2. The **PID** running on the STM32 compares it with the setpoint and outputs a **signed command from −100 % to +100 %**.
3. The sign sets the direction, which the **DRV8871** applies by swapping which input gets PWM. Current flowing one way heats the block and the other way cools it.
4. The **INA219** measures the actual Peltier current and supply voltage, for the safety limits and the log.
5. Every sample is streamed over **UART as CSV** (`time, setpoint, temp, output, current`) and plotted on the laptop with Python.

### 2.3 Proposed pin map

These are proposals. Confirm them in CubeMX or the board manual (**UM2505**) before wiring.

| Function | MCU pin | Nucleo header | Peripheral / mode | Notes |
|---|---|---|---|---|
| Status LED (LD2) | PA5 | D13 | GPIO out | Already verified in Stage 2 |
| User button (B1) | PC13 | — | GPIO in | Optional: start/stop the loop or change the setpoint |
| UART TX / RX to PC | PA2 / PA3 | ST-LINK VCP | LPUART1, AF12 (**confirmed working**) | Shows up as `/dev/cu.usbmodem*` on the Mac, 115200 8N1 |
| DS18B20 DQ | PA10 | D2 | GPIO open-drain + 4.7 kΩ pull-up to 3.3 V | Bit-banged 1-Wire |
| DRV8871 IN1 | PA8 | D7 | TIM1_CH1 PWM | ~20 kHz |
| DRV8871 IN2 | PA9 | D8 | TIM1_CH2 PWM | |
| INA219 SCL / SDA | PB8 / PB9 | D15 / D14 | I2C1 | Default address 0x40 |
| µs timing for 1-Wire | — | — | TIM6/TIM7 at 1 MHz, or the DWT cycle counter | Internal only |
| Fan (optional) | spare GPIO | — | Logic-level N-MOSFET | Or wire the fan straight to 12 V, always on |

### 2.4 Power design

- **Logic side:** the Nucleo is powered from the laptop over USB. The DS18B20 and INA219 run from the Nucleo's 3.3 V rail.
- **Power side:** the 12 V 3 A SMPS goes through a fuse and the INA219 shunt to the DRV8871 VM pin (the Peltier supply), and also feeds the fan.
- **Grounds** are joined at **one point**, near the DRV8871, so Peltier current never flows through the Nucleo or the USB cable.
- **Bulk capacitor:** put 470 µF / 25 V electrolytic plus 100 nF ceramic at DRV8871 VM, as close to the pins as possible.
- **Current budget:** the TEC1-12703 draws up to about 3 A at 12 V. The DRV8871 limits current at I_trip ≈ 64 / R_ILIM(kΩ) A, which is about 2 A with the common 30 kΩ breakout resistor. The fan takes about 0.2–0.5 A. The plan is to cap the Peltier at about 2 A, which keeps the 3 A supply within budget.
- ⚠️ **Never run 2–3 A through breadboard rails or thin jumper wires.** Use screw terminals or Wago connectors and 18–20 AWG wire on the power path.

### 2.5 Control design

- **Sample period:** 1 s. The DS18B20 at 12-bit needs 750 ms per conversion, and the thermal time constants are tens of seconds, so 1 s is enough.
- **Controller:** PI first, adding D only if the data shows it's needed. It will use output clamping to ±max duty, anti-windup (conditional integration or clamping), and a small deadband around zero so the output doesn't chatter between heating and cooling.
- **Direction changes** go through a short coast (both inputs low) before reversing.
- **Tuning method:** in Stage 4, record open-loop step responses in both directions and fit a first-order-plus-dead-time model (gain K, time constant τ, dead time θ). Compute starting PI gains from the model (SIMC or Ziegler–Nichols step-response rules), then refine on hardware. Documenting this is a strong portfolio point.
- **Setpoint range (proposed):** about 15–45 °C. Bangalore's dew point is often around 18–20 °C, so cooling below that will make condensation form on the block. Test that range deliberately and keep it away from the electronics.

### 2.6 Safety requirements (firmware)

| Condition | Action |
|---|---|
| DS18B20 missing (no presence pulse) or CRC failure 3 times in a row | Output OFF, LED fast blink, report over UART |
| Block temperature > 60 °C or < 5 °C | Output OFF (latch until reset) |
| INA219 current > 2.5 A | Output OFF |
| Firmware hang | Independent watchdog (IWDG) resets the MCU; output defaults OFF at boot |
| Fan / heatsink | **Never power the Peltier without the hot side on the heatsink with the fan running.** A bare Peltier overheats within seconds. |

---

## 3. Bill of Materials

Status key: **Bought** = listed as purchased in the project notes (full BOM ≈ ₹6,800 of a ₹15,000 budget). **Check** = likely needed; confirm you have it or buy it.

### 3.1 Core electronics

| # | Item | Spec | Qty | Purpose | Status |
|---|---|---|---|---|---|
| 1 | NUCLEO-G491RE | STM32G491RE, Cortex-M4F up to 170 MHz, on-board ST-LINK V3 | 1 | Controller | Bought ✅ (in hand, verified) |
| 2 | Peltier module TEC1-12703 | 12 V, I_max ≈ 3 A, Q_max ≈ 27 W, ΔT_max ≈ 66 °C, 40×40 mm | 1 | Heating/cooling actuator | Bought |
| 3 | DRV8871 H-bridge breakout | 6.5–45 V, 3.6 A peak, built-in current limit (R_ILIM) | 1 | Bidirectional Peltier drive | Bought |
| 4 | DS18B20 waterproof probe | ±0.5 °C (−10…85 °C), 9–12-bit, 1-Wire | 1 (2 recommended) | Block temperature | Bought |
| 5 | INA219 breakout | I²C, 0.1 Ω shunt, ±3.2 A, bus voltage up to 26 V | 1 | Current/voltage monitoring | Bought |
| 6 | 12 V 3 A SMPS | Regulated DC | 1 | Power side supply | Bought |

### 3.2 Thermal and mechanical

| # | Item | Spec | Qty | Purpose | Status |
|---|---|---|---|---|---|
| 7 | Aluminium block | Roughly Peltier footprint (40×40 mm), 10–20 mm thick, with a hole for the probe | 1 | Controlled thermal mass | Bought |
| 8 | CPU cooler + fan (repurposed) | 12 V fan | 1 | Hot-side (or cold-side) heat rejection | Bought |
| 9 | Thermal paste | Any CPU paste | 1 tube | Peltier ↔ block ↔ heatsink interfaces | Check |
| 10 | Thermal insulation foam / EVA sheet | 5–10 mm | small sheet | Insulate the block to reduce losses and condensation drips | Check |
| 11 | M3 screws, nuts, nylon washers (or a clamp) | — | set | Even clamping pressure on the Peltier sandwich | Check |
| 12 | Thermal epoxy or paste for the probe hole | — | small | Good sensor-to-block contact | Check |

### 3.3 Passives and wiring

| # | Item | Spec | Qty | Purpose | Status |
|---|---|---|---|---|---|
| 13 | Resistor 4.7 kΩ | ¼ W | 2 | 1-Wire pull-up | Check |
| 14 | Electrolytic capacitor | 470 µF, ≥ 25 V | 2 | DRV8871 VM bulk decoupling | Check |
| 15 | Ceramic capacitor | 100 nF | 5 | Local decoupling | Check |
| 16 | Fuse + holder (or polyfuse) | 3 A slow-blow | 1 | Protect the 12 V wiring | Check |
| 17 | DC barrel jack to screw terminal adapter | 5.5×2.1 mm, matching the SMPS | 1 | Clean supply connection | Check |
| 18 | Screw terminals / Wago lever connectors | ≥ 5 A | several | Power path (not the breadboard) | Check |
| 19 | Hook-up wire | 18–20 AWG (power), 22–24 AWG (signal) | — | Wiring | Check |
| 20 | Breadboard + jumper wires (M-M, M-F) | — | 1 set | Signal-side prototyping | Check |
| 21 | Logic-level N-MOSFET with R_DS(on) specified at V_GS ≤ 3.3 V (e.g. AO3400, SOT-23, needs an adapter to breadboard; IRLZ44N is only specified down to V_GS = 4 V, so it's marginal at 3.3 V) + flyback diode (SS14 Schottky if PWM'd, 1N4007 fine for on/off) | — | 1 each | Optional fan control | Optional |
| 22 | Heat-shrink, solder, flux, Kapton tape | — | — | Assembly | Check |

### 3.4 Tools

| Tool | Used for | Status |
|---|---|---|
| Soldering iron + stand | Headers, breakouts, wiring | Check |
| Digital multimeter | Voltages, continuity, current sanity checks | Check |
| USB logic analyzer (8 ch, 24 MHz, Saleae-clone) + PulseView/sigrok | 1-Wire timing, PWM, I²C decoding | Check |
| Reference thermometer (or ice water at 0 °C, boiling water at ~100 °C) | DS18B20 sanity check | Optional |
| USB data cable for the Nucleo | Power, flashing, VCP | In hand ✅ |

### 3.5 Software

| Tool | Version | Status |
|---|---|---|
| VS Code + STM32Cube for VS Code extension | 3.10.0 | Installed ✅ |
| STM32CubeCLT (GCC, CMake, Ninja, CubeProgrammer CLI) | 1.22.0 | Installed ✅ |
| STM32CubeMX | 6.18.0 | Installed ✅ |
| Serial terminal (`screen`, CoolTerm, or a VS Code serial monitor) | — | To set up (Stage 3) |
| PulseView (sigrok) | — | To install (Stage 3) |
| Python 3 + pandas + matplotlib | — | To set up (Stage 4, for logging and plots) |
| KiCad | 8.x or newer | To install (Stage 6) |
| Git + GitHub repo | — | Recommended now, for portfolio history |

---

## 4. Plan of Action (Stages)

Each stage has a **done-when** checklist. Don't move on until it's all ticked and logged in PROGRESS.md.

### Stage 0: Toolchain ✅
- [x] Install STM32CubeCLT, CubeMX and the VS Code extension
- [x] Build and flash from the terminal (CMake + Ninja + STM32_Programmer_CLI)

### Stage 1: Soldering practice
- [ ] Practice through-hole joints and header soldering on scrap board
- [ ] Solder the headers on the DRV8871 and INA219 breakouts

**Done when:** joints are shiny and concave, with no bridges, and continuity is checked with the multimeter.

### Stage 2: Nucleo bring-up / LED blink ✅
- [x] Blink LD2 (PA5) with a known delay
- [x] Flash and verify from VS Code on macOS (bare-metal registers + SysTick)

**Done when:** the LED blinks at the programmed rate and the flash verifies. ✅

### Stage 3: Temperature sensing (DS18B20 + UART) ← next
- [x] **3a UART:** send "hello" to the laptop over the ST-LINK virtual COM port at 115200 baud
- [x] **3b Microsecond timing:** set up a 1 MHz timer (TIM6) and verify the timing (checked against the CPU cycle counter; logic-analyzer check optional)
- [x] **3c 1-Wire reset/presence:** wire the DS18B20 (VDD 3.3 V, GND, DQ with a 4.7 kΩ pull-up) and detect the presence pulse
- [x] **3d Read ROM:** read the 64-bit ROM code (family code 0x28) and check its CRC-8
- [x] **3e Temperature:** send Skip ROM (0xCC) → Convert T (0x44) → wait 750 ms → Read Scratchpad (0xBE), check the CRC, and print °C
- [x] **3f Validation (partial, see note):** direction check with an ice pack ✅ (24.9 → 3.3 °C, smooth); accuracy check against ice water ≈ 0 °C **skipped by choice**; long run: **294 consecutive reads, 0 CRC errors** (target was 1,000, stopped at 5 minutes)

**Done when:** a stable temperature stream prints on the laptop, and the logic-analyzer captures of reset, write and read slots are saved for the log.

### Stage 4: Power stage, open loop
- [ ] **4a** Wire the INA219 and read the 12 V bus voltage over I²C (I²C decode captured on the logic analyzer)
- [ ] **4b** Drive the DRV8871 with **no load**: check PWM on IN1/IN2 with the logic analyzer and the output voltage with the multimeter
- [ ] **4c** Assemble the thermal stack: heatsink + paste + Peltier + paste + Al block, with the probe in the block, clamped evenly
- [ ] **4d** Apply fixed duty (20 / 40 / 60 %) in **both directions**, with the fan always on, and log temperature and current
- [ ] **4e** Record step responses and fit the K, τ, θ model in Python for each direction
- [ ] **4f** Implement and test the safety cut-offs (over-temperature, over-current, sensor fault)

**Done when:** heating and cooling both work, the current matches expectations, the safety trips have been tested deliberately, and the step-response plots are saved.

### Stage 5: Closed loop (PID)
- [ ] PI controller with clamping, anti-windup, direction deadband and coast-on-reverse
- [ ] Initial gains from the Stage 4 model, then tune on hardware
- [ ] Setpoint change over UART commands (e.g. `S 35.0`) or the B1 button
- [ ] Tests: step up (ambient → 40 °C), step down (40 → 20 °C), disturbance (touch the block, or stop the fan briefly while watching the limits)
- [ ] Add the IWDG watchdog

**Done when (proposed targets, adjust after Stage 4 data):** steady-state error ≤ ±0.5 °C, overshoot ≤ 1 °C, settles in both directions, and the plots for each test are logged.

### Stage 6: PCB (JLCPCB)
- [ ] **Recommended first:** a **Nucleo shield PCB** (Arduino headers) that carries the DRV8871, INA219, 1-Wire pull-up, terminals, fuse and bulk capacitors. It's lower risk than a full custom MCU board.
- [ ] Schematic → ERC → layout (wide power traces, star ground, keep-out between the power and signal sides) → DRC → Gerbers → order
- [ ] Bring up the board one subsystem at a time, in the same order as Stages 3 to 5
- [ ] (Stretch) A full custom board with an STM32G4 chip-down design

**Done when:** the closed loop runs on the PCB with the same performance as on the breadboard.

### Stage 7: Documentation and portfolio
- [ ] GitHub repo: firmware, KiCad files, Python scripts, README
- [ ] Final write-up: goal → architecture → design decisions → debugging stories → results (plots) → what I'd change
- [ ] Short demo video (setpoint step with a live plot)

---

## 5. Open Decisions

| Decision | Options | Leaning |
|---|---|---|
| Firmware style | Keep bare-metal registers (as in the LED blink), or switch to CubeMX + HAL | **Decided 2026-09-27: bare-metal**, using the CMSIS device header for register names. Fallback: HAL/LL for I²C only if it becomes a time sink. |
| Core clock | Stay on 16 MHz HSI, or configure the PLL to 170 MHz | 16 MHz is plenty for this project; change it only if needed |
| PWM frequency | ~20 kHz (inaudible) vs lower | ~20 kHz. Raw PWM on a Peltier is less efficient than smooth DC; note this as a known limitation or a future improvement (LC filter) |
| Where the sensor sits | In the block (controlled variable) vs on the Peltier face | In the block |
| Second DS18B20 | Also monitor heatsink temperature | Nice to have for safety and for the write-up |

---

## 6. Key Risks

| Risk | Mitigation |
|---|---|
| Peltier overheats and fails if run without a heatsink | Hard rule: the fan runs and the heatsink is mounted before any power; firmware over-temperature cut-off |
| Breadboard or jumpers melt at 2–3 A | Power path only through terminals and thick wire |
| Ground loop or noise from PWM corrupts 1-Wire/I²C | Single-point ground, bulk capacitors, keep signal wires away from the Peltier leads |
| Condensation when cooling below the dew point | Limit the setpoint range and insulate the block |
| 1-Wire timing wrong at the bit level | Verify every slot on the logic analyzer before trusting any reading |
| DRV8871 runs hot at ~2 A: P = I²·R_DS(on) ≈ 4 × 0.565 Ω ≈ 2.3 W (datasheet typical), more when warm | Measure its temperature in Stage 4 (second DS18B20); keep the current limit; check the datasheet's thermal resistance and shutdown temperature |
| Losing track of what was tried | PROGRESS.md entry after every session |
