> **Archived on 2026-10-04.** The Obsidian vault AIOS (`~/AIOS/03 Projects/Peltier Temperature Controller/`, start at `00 Overview/(C) Peltier Controller Hub.md`) is now the only place project notes are kept. This file stays as it was on that date for reference; don't update it.

# LEARN.md: My Embedded Systems Notes

These are my personal study notes for the Peltier temperature controller project. [PLAN.md](PLAN.md) says **what** we'll build and [PROGRESS.md](PROGRESS.md) says **what happened**. This file explains **why things work the way they do**, so I can reuse the ideas in future projects.

**How to use this file**
- Each section follows the same pattern: *concept → how we used it → why → what to read → check yourself*.
- A new section is added at each project stage.
- Re-read the **Check yourself** questions a few days later. If you can't answer one, re-read that section.
- 📖 marks reading material. 🔧 marks a hands-on exercise to try on the board.

---

## Contents
1. [The big picture: what's on the Nucleo board](#1-the-big-picture-whats-on-the-nucleo-board)
2. [The toolchain: from C code to a running chip](#2-the-toolchain-from-c-code-to-a-running-chip)
3. [What happens when the chip powers on](#3-what-happens-when-the-chip-powers-on)
4. [Memory-mapped I/O: how C code controls hardware](#4-memory-mapped-io-how-c-code-controls-hardware)
5. [Bit manipulation: the core embedded C skill](#5-bit-manipulation-the-core-embedded-c-skill)
6. [Clocks: why nothing works until you enable it](#6-clocks-why-nothing-works-until-you-enable-it)
7. [GPIO: making a pin an output](#7-gpio-making-a-pin-an-output)
8. [SysTick: making an accurate delay](#8-systick-making-an-accurate-delay)
9. [Verifying without looking: reading registers over SWD](#9-verifying-without-looking-reading-registers-over-swd)
10. [Bare-metal vs HAL: the decision](#10-bare-metal-vs-hal-the-decision)
11. [Engineering habits from this project](#11-engineering-habits-from-this-project)
12. [Stage 3 concepts: UART, timers and 1-Wire](#12-stage-3-concepts-uart-timers-and-1-wire)
13. [Coming up: concepts for the next stages](#13-coming-up-concepts-for-the-next-stages)
14. [Reading list](#14-reading-list)
15. [Glossary](#15-glossary)
16. [Knowledge status and open questions](#16-knowledge-status-and-open-questions)
17. [Prerequisite modules](#17-prerequisite-modules)
18. [Circuit fundamentals in this project](#18-circuit-fundamentals-in-this-project)

---

## 1. The big picture: what's on the Nucleo board

The NUCLEO-G491RE is really **two boards in one**:

```
 ┌───────────────────────────── NUCLEO-G491RE ─────────────────────────────┐
 │  ┌──────────────────┐   SWD (2 wires)   ┌──────────────────────────────┐│
 │  │ ST-LINK V3       │──────────────────►│ STM32G491RE (target MCU)     ││
USB─►│ (debugger chip)  │   UART (VCP)      │ ARM Cortex-M4F, up to 170 MHz││
 │  │                  │◄─────────────────►│ 512 KB Flash, 112 KB RAM     ││
 │  └──────────────────┘                   │ LD2 on PA5, button B1 on PC13││
 │                                          └──────────────────────────────┘│
 └──────────────────────────────────────────────────────────────────────────┘
```

- **Target MCU (STM32G491RE):** the chip that runs *my* code. A microcontroller is a CPU plus memory plus peripherals (GPIO, timers, UART, I²C, ADC…) on one chip.
- **ST-LINK:** a separate chip on the board that talks to the laptop over USB. It (1) **programs and debugs** the target through SWD and (2) acts as a **USB-to-serial bridge** (the Virtual COM Port, or VCP), which we'll use in Stage 3 to print text.

**Why this matters:** without the ST-LINK you'd need an external debugger probe. A Nucleo is a microcontroller plus a debugger, sold as a development kit.

📖 **UM2505**: STM32G4 Nucleo-64 user manual. Look at the block diagram, the LED/button section and the pin-out tables.

**Check yourself**
- Which chip runs my program, and which one talks to the laptop?
- Name two jobs the ST-LINK does.

---

## 2. The toolchain: from C code to a running chip

```
 main.c ──┐                                          ┌── LED_BLINK.elf ──► STM32_Programmer_CLI ──► Flash memory
 startup.S┼─► arm-none-eabi-gcc ──► .o files ──► linker┤    (machine code +      (over SWD via ST-LINK)
 syscall.c┘     (compile)            (objects)  + .ld  └──   addresses + debug info)
          ▲                                     script
          └── CMake describes the project, Ninja runs the commands
```

| Tool | What it does | Why it's needed |
|---|---|---|
| **arm-none-eabi-gcc** | Compiler: turns C into ARM machine code | My Mac's CPU is different from the STM32's, so this is **cross-compiling**. The name means: `arm` target, `none` = no operating system, `eabi` = the Embedded ARM calling convention. |
| **Linker + linker script** (`stm32g491xe_flash.ld`) | Joins all the `.o` files and decides **which address each piece goes to** | The chip has flash at `0x08000000` and RAM at `0x20000000`. The linker script tells the linker that memory map. |
| **Startup file** (`startup_stm32g491xx.S`) | Assembly code that runs *before* `main()` | Sets up memory so C code can run. See §3. |
| **CMake** | Describes the project: files, flags, targets | Makes one portable build description. `CMakePresets.json` defines **Debug** (no optimisation, full debug info) and **Release** (optimised). |
| **Ninja** | Actually runs the compile/link commands, quickly and only for changed files | CMake generates the Ninja files. |
| **STM32_Programmer_CLI** | Writes the `.elf` into flash over SWD | `-w` write, `-v` verify (read back and compare), `-rst` reset so the new program starts. |

**How we used it**
```bash
cmake --preset Debug          # configure: generate Ninja build files
cmake --build --preset Debug  # compile + link → build/Debug/LED_BLINK.elf
STM32_Programmer_CLI -c port=SWD -w build/Debug/LED_BLINK.elf -v -rst
```
Our LED blink used **about 1 KB of flash** out of 512 KB.

**Why use the command line instead of clicking buttons?** Every step can be repeated, logged and automated, and you understand what the buttons actually do. The VS Code "Build" button runs these same commands.

**`.elf` vs `.bin` vs `.hex`:** an `.elf` holds the machine code **plus the address where each piece belongs, plus debug symbols** (function names, line numbers). A `.bin` is only the raw bytes, with no addresses. The programmer and the debugger prefer `.elf`.

📖 *Bare-metal programming guide* by cpq, <https://github.com/cpq/bare-metal-programming-guide>. It builds exactly this pipeline from zero. Read the first half.
📖 *Making Embedded Systems* by Elecia White, chapter 2 (toolchains and debugging).

**Check yourself**
- Why can't I compile STM32 code with the Mac's normal `gcc`?
- What would go wrong without a linker script?
- What does `-v` add to the flash command, and why is it worth the extra second?

---

## 3. What happens when the chip powers on

When the chip is reset (power-on, reset button, or `-rst`):

1. The Cortex-M4 reads **address `0x08000000`** (the start of flash). The first word is the **initial stack pointer**. The second word is the **address of `Reset_Handler`**. Together these are the start of the **vector table**.
2. `Reset_Handler` (in `startup_stm32g491xx.S`):
   - calls `SystemInit()` (a *weak* empty function in our project, which we could override to set up clocks)
   - **copies `.data`** (global variables with starting values) from flash to RAM
   - **zeroes `.bss`** (global variables without starting values)
   - calls `main()`
3. `main()` must **never return**. There is no operating system to return to, so embedded programs end in an infinite loop: `for (;;) { … }`.

**Why this matters:** if a global variable has a garbage value, or the program crashes before `main`, the cause is here. It's also why the *order* of memory in the linker script matters.

**After reset the chip runs on its internal 16 MHz oscillator (HSI).** We haven't changed that, so every timing calculation in our code assumes **16 MHz**.

📖 **PM0214**: STM32 Cortex-M4 programming manual, section on the vector table and reset.
📖 Open `Src/startup_stm32g491xx.S` and find each step above. The file is short.

**Check yourself**
- What are the first two words in flash used for?
- Why does `main()` end in `for(;;)`?
- What's the difference between `.data` and `.bss`?

---

## 4. Memory-mapped I/O: how C code controls hardware

**Key idea:** on an STM32, every peripheral's control registers sit at a **fixed memory address**. Writing to that address controls the hardware. There is no special "hardware instruction"; it's just a memory write.

```c
#define GPIOA_ODR (*(volatile uint32_t *)0x48000014UL)
GPIOA_ODR |= (1u << 5);   // PA5 goes HIGH, so the LED turns on
```

Reading `(*(volatile uint32_t *)0x48000014UL)` from the inside out:
- `0x48000014UL` is a number (the address)
- `(volatile uint32_t *)` treats that number as a pointer to a 32-bit register
- `*` dereferences it, so it can be read and written like a variable

**Where does `0x48000014` come from?** The **reference manual (RM0440)**:
- Memory map chapter: GPIOA starts at **`0x48000000`**
- GPIO registers chapter: ODR is at **offset `0x14`**
- `0x48000000 + 0x14 = 0x48000014`

The same method gives every register we used:

| Register | Base | Offset | Address | Purpose |
|---|---|---|---|---|
| RCC_AHB2ENR | RCC `0x40021000` | `0x4C` | `0x4002104C` | Turn peripheral clocks on |
| GPIOA_MODER | GPIOA `0x48000000` | `0x00` | `0x48000000` | Pin mode |
| GPIOA_ODR | GPIOA `0x48000000` | `0x14` | `0x48000014` | Pin output level |
| SYST_CSR / RVR / CVR | SysTick `0xE000E010` | `0x0 / 0x4 / 0x8` | `0xE000E010…18` | SysTick timer (part of the ARM core, so it's documented in PM0214, not RM0440) |

### Why `volatile`?
The compiler optimises by assuming memory only changes when *your code* changes it. A hardware register can change on its own (a flag getting set, for example), and writing to it has *side effects*. `volatile` tells the compiler to **really perform every read and write, in order, and not cache or remove them**. Without it, a loop that waits for a flag can become an infinite loop at higher optimisation levels.

**Next improvement:** ST provides a **CMSIS device header** (`stm32g4xx.h`) that defines all these as structs, so we can write `GPIOA->ODR` instead of typing addresses. It's the same bare-metal approach, with fewer typos.

📖 **RM0440**: STM32G4 reference manual. Read the *Memory map* table and the *GPIO registers* section. It's a big document; don't read it front to back. Use it like a dictionary.

**Check yourself**
- Find the address of `GPIOA_IDR` (input data register) yourself in RM0440.
- What might happen if you remove `volatile` from the SysTick flag read?

---

## 5. Bit manipulation: the core embedded C skill

A 32-bit register usually holds many independent settings, so you must change **only the bits you mean to** and leave the rest alone.

| Goal | Code | Example |
|---|---|---|
| Set bit n | `REG |= (1u << n);` | Turn on the GPIOA clock: `RCC_AHB2ENR |= (1u << 0);` |
| Clear bit n | `REG &= ~(1u << n);` | LED off: `GPIOA_ODR &= ~(1u << 5);` |
| Toggle bit n | `REG ^= (1u << n);` | Blink: `GPIOA_ODR ^= (1u << 5);` |
| Test bit n | `if (REG & (1u << n))` | SysTick flag: `SYST_CSR & (1u << 16)` |
| Write a multi-bit field | `REG = (REG & ~(mask << pos)) | (value << pos);` | Set PA5's mode: `mask = 3`, `pos = 10`, `value = 1` |

**The "field write" pattern (read-modify-write)** is the most important one:
1. **Read** the register.
2. **Clear** the field with `& ~(mask << pos)`.
3. **Set** the new value with `| (value << pos)`.
4. **Write** it back.

**Why `1u` and not `1`?** `1` is a *signed* int. `1 << 31` on a signed int is undefined behaviour in C. `1u` is unsigned and always safe.

⚠️ **Read-modify-write is not atomic.** If an interrupt changes the same register between the read and the write, its change is lost. STM32 GPIOs have **BSRR** (bit set/reset register) for this: writing `1 << n` sets pin n and writing `1 << (n+16)` clears it, in one write with no read. We'll use it once interrupts appear.

🔧 **Try it:** rewrite the LED on/off using `GPIOA_BSRR` (offset `0x18`) instead of ODR.

**Check yourself**
- Write the code that sets bits 3 and 4 of a register to `10` (binary) without touching the other bits.
- Why is BSRR safer than `ODR ^=`?

---

## 6. Clocks: why nothing works until you enable it

**Concept:** to save power, almost every STM32 peripheral starts **switched off**: its clock is gated. A peripheral with no clock ignores writes, so your code "runs" but nothing happens. This is one of the most common beginner bugs.

**How we used it**
```c
RCC_AHB2ENR |= (1u << 0);   // bit 0 = GPIOAEN, so GPIOA gets a clock
(void)RCC_AHB2ENR;          // read back: makes sure the enable has taken effect
```
- **RCC** = Reset and Clock Control, the block that controls every clock on the chip.
- GPIO ports are on the **AHB2** bus on the G4, so their enable bits are in `AHB2ENR`. Other peripherals are on APB1/APB2 and have their own ENR registers.
- **The dummy read-back:** RM0440 notes that a peripheral needs a couple of clock cycles after being enabled before you access it. Reading the register back forces the write to complete first. It's a cheap, standard trick.

**Rule for every future peripheral** (UART, timers, I²C): first find its clock-enable bit in the RCC chapter, then configure it.

📖 RM0440, *RCC* chapter: the clock tree diagram and the `RCC_AHB2ENR`, `RCC_APB1ENR1` and `RCC_APB2ENR` registers.

**Check yourself**
- My GPIO code compiles and flashes, but the pin never changes. What's the first thing to check?
- Which bus is USART2 on, and which ENR register enables it? (Look it up; we need this for Stage 3.)

---

## 7. GPIO: making a pin an output

**Concept:** each GPIO pin can be configured in one of four modes, using **2 bits per pin** in the `MODER` register:

| MODER bits | Mode | Used for |
|---|---|---|
| `00` | Input | Buttons, digital sensors |
| `01` | **General-purpose output** | LEDs, enable pins |
| `10` | Alternate function | Connecting the pin to a peripheral (UART TX, PWM, I²C) |
| `11` | Analog | ADC, or lowest power. **This is the reset state on the G4.** |

**How we used it:** PA5 (LD2) uses MODER bits **[11:10]** (pin 5 × 2 = bit 10).
```c
GPIOA_MODER = (GPIOA_MODER & ~(3u << (5 * 2))) | (1u << (5 * 2));   // 11 → 01
```
**Why we clear first:** after reset the G4's pins are in analog mode (`11`). If we only OR in `01`, the result stays `11`. We must clear both bits and then set `01`. This is exactly why the field-write pattern from §5 matters.

**Other GPIO registers you'll meet:** `OTYPER` (push-pull vs **open-drain**, which we need for 1-Wire in Stage 3), `OSPEEDR` (edge speed), `PUPDR` (internal pull-up/down), `IDR` (read inputs), `AFR[L/H]` (which alternate function).

🔧 **Try it:** read the blue user button B1 (PC13) through `GPIOC_IDR` and turn the LED on only while it's pressed. Remember to enable the GPIOC clock first. B1 is active-low on this board, so check UM2505.

**Check yourself**
- Which MODER bits control PA10?
- What's the difference between push-pull and open-drain? (Hint: 1-Wire needs open-drain. Why?)

---

## 8. SysTick: making an accurate delay

**Concept:** SysTick is a simple **24-bit down-counter built into every Cortex-M core**. It counts down from a *reload value* to 0 at the CPU clock rate. Each time it reaches 0, it sets a flag (COUNTFLAG) and reloads.

**The maths:**
```
Clock = 16 MHz, so 1 tick = 1/16,000,000 s = 62.5 ns
Want 1 ms = 0.001 s → 0.001 × 16,000,000 = 16,000 ticks
It counts reload…0 inclusive, so RELOAD = 16,000 − 1 = 15,999
```

**How we used it**
```c
SYST_RVR = 16000u - 1u;          // reload value → 1 ms period
SYST_CVR = 0;                    // clear the current count
SYST_CSR = (1u << 2) | (1u << 0);// bit 2 = use CPU clock, bit 0 = enable

static void delay_ms(uint32_t ms) {
    while (ms--) {
        while (!(SYST_CSR & (1u << 16))) { }   // wait for COUNTFLAG = 1 ms passed
    }
}
```
COUNTFLAG **clears itself when read**, so each loop waits for exactly one new 1 ms tick.

**Why not one long SysTick period?** The counter is 24-bit, so the maximum reload is 2²⁴ − 1 ≈ 16.7 million ticks, which is about **1.05 s** at 16 MHz. A longer delay needs counting of many small ticks. That's why the delay function counts milliseconds. (It's also why the "100 second" delay in the first request needed a loop anyway, and why checking units matters: seconds and milliseconds differ by a factor of 1000.)

**Limitation, and what comes next:** this is a **busy-wait**. The CPU does nothing useful while waiting. In the real controller we need to read the sensor, run the PID and print data "at the same time". The standard fix is to enable the SysTick **interrupt** (CSR bit 1), increment a millisecond counter in `SysTick_Handler`, and have the main loop check the time. We'll do this before Stage 5.

📖 **PM0214**, *SysTick timer* section (only 4 registers, a very short read).
📖 Joseph Yiu, *The Definitive Guide to ARM Cortex-M3 and Cortex-M4 Processors*, chapters on SysTick and exceptions.

**Check yourself**
- What reload value gives a 1 ms tick if the clock is 170 MHz?
- Why is `delay_ms` a problem once we need to do several things at once?

---

## 9. Verifying without looking: reading registers over SWD

**Concept:** "it looks like it works" isn't evidence. The debugger can **read any memory address on the running chip** without stopping it.

**How we used it**
```bash
STM32_Programmer_CLI -c port=SWD mode=HOTPLUG -r32 0x48000014 1
# → 0x48000014 : 00000000   (bit 5 = 0, so PA5 is LOW, so the LED is OFF)
```
- `mode=HOTPLUG` connects **without resetting** the chip, so we see its live state.
- `-r32 <addr> 1` reads one 32-bit word.

**Why this matters:** this is how you debug when the output isn't visible, for example a pin that should drive a MOSFET, or a peripheral that should be enabled. You can check each step: is the clock enabled (read RCC)? Is the pin an output (read MODER)? Is the output high (read ODR)? This splits a problem in half at every check, instead of guessing.

**The debugging mindset:** follow the chain of cause and effect and check each link. For a pin: clock → mode → output register → physical pin (multimeter or logic analyzer) → the device it drives.

**Check yourself**
- If the LED doesn't turn on, which three registers would you read, and in what order?

---

## 10. Bare-metal vs HAL: the decision

| | Bare-metal (registers) | HAL (ST's library) |
|---|---|---|
| What you write | `GPIOA->ODR |= …` | `HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_SET)` |
| Understanding | You know exactly what the hardware does | Details are hidden behind functions |
| Speed of development | Slower at first | Fast, especially with CubeMX's pin GUI |
| Code size and overhead | Tiny (our blink ≈ 1 KB) | Larger |
| Portability | Tied to this chip family | Easier to move between STM32s |
| Industry | Used for drivers, timing-critical code, small MCUs | Very common for product firmware |

**Decision for this project:** **bare-metal**, with the CMSIS header for register names. The goal is learning and a portfolio that shows register-level understanding. The peripherals we need are few and small. HAL (or its lighter sibling, **LL**, the low-layer drivers) is a fallback for a single peripheral if it becomes a time sink.

**Reusable lesson:** knowing the registers makes you better at using HAL too. When HAL "doesn't work", you'll know which register to read (§9).

---

## 11. Engineering habits from this project

These apply to every future project, not just this one.

1. **One subsystem at a time.** Add one thing, prove it works, then add the next. When something breaks, you know it's the last thing you added.
2. **Define "done" before you start.** Each stage in PLAN.md has a *done when* checklist.
3. **Prototype before committing.** Breadboard before PCB: mistakes are cheap on a breadboard and expensive on a PCB.
4. **Separate power from logic.** Our Peltier runs on its own 12 V supply and the Nucleo on USB, with only the grounds joined. A fault on the power side can't kill the laptop's USB port.
5. **Measure, don't assume.** Register read-backs, logic-analyzer captures, multimeter readings. Save them as evidence.
6. **Log reasoning, not just results.** PROGRESS.md records *why* each decision was made and what went wrong. Six months later, that's the part you'll have forgotten, and it's what makes a portfolio convincing.
7. **Check units and orders of magnitude.** s vs ms, mA vs A. The "100 seconds" moment shows why.
8. **Design around what you can debug.** We picked a Peltier partly because slow temperature changes can be watched with serial output and a logic analyzer, with no oscilloscope needed.

---

## 12. Stage 3 concepts: UART, timers and 1-Wire

### 12.1 UART: sending text one bit at a time
**Concept:** UART sends a byte as a stream of bits on one wire, with **no clock wire**. Both ends agree on a speed (the **baud rate**, here 115200 bits/s) in advance. Each byte goes out as: 1 start bit (low), 8 data bits (least significant first), 1 stop bit (high) = "8N1". Each bit lasts 1/115200 s ≈ 8.7 µs.

**How we used it:**
- The ST-LINK chip on the Nucleo has a **USB-to-serial bridge**. It's wired to the MCU's **LPUART1** on **PA2 (TX) / PA3 (RX)**. The Mac sees it as `/dev/cu.usbmodemXXXX`.
- **Alternate function:** a GPIO pin can be handed over to a peripheral. PA2 in MODER mode `10` plus AFRL value 12 connects it to LPUART1_TX. The AF number for each pin comes from the *datasheet* alternate-function table, not the reference manual.
- **Baud rate:** for LPUART, `baud = 256 × f_clk / BRR`, so `BRR = 256 × 16,000,000 / 115,200 = 35,556`. (A normal USART uses a different formula. Always take the formula from the chapter of the peripheral you're using.)
- **Sending:** wait until the **TXE** flag (transmit data register empty) is 1, then write the byte to **TDR**. Writing TDR starts the transmission automatically.
- Numbers are printed by our own small functions (`uart_put_u32`, `uart_put_hex8`) instead of `printf`, which is big and pulls in a lot of library code.

📖 RM0440, *LPUART* chapter: the register list and the baud rate formula.
🔧 **Try it:** change the baud rate to 9600 in the firmware only (not in the Mac's terminal). What do you see? This shows why both sides must agree.

**Check yourself**
- Why does UART not need a clock wire, and what breaks if the baud rates differ?
- Where do you look up which alternate-function number connects PA2 to LPUART1?

### 12.2 A microsecond timer
**Concept:** a hardware timer is a counter that increments on every tick of a clock, and it runs by itself while the CPU does other things. **TIM6** is a *basic timer*: just a 16-bit counter with a prescaler.

**How we used it:**
- Timer clock = 16 MHz. **Prescaler = 15** divides by (15 + 1) = 16, so the counter ticks at **1 MHz = 1 µs per tick**.
- **Auto-reload = 0xFFFF**, so the counter counts 0 to 65535 and wraps, giving a free-running microsecond clock.
- Writing `EGR.UG = 1` forces the prescaler value to load immediately, otherwise the new prescaler only takes effect after the next wrap.
- `delay_us(n)` remembers the start value and loops until `(CNT - start) & 0xFFFF >= n`. **Subtracting and masking** makes it correct even when the counter wraps in the middle of the delay. This trick works for any free-running counter.
- **Why not SysTick for this?** SysTick was fine for milliseconds, but its 62.5 ns tick makes short delays awkward, and we want SysTick free for other things later.

**Proving it works:** the Cortex-M4 has a **DWT cycle counter** that counts CPU cycles exactly. We time 1000 × `delay_us(1000)` with it: the ideal result is 16,000,000 cycles and we measured 16,049,353, which is **0.3 % slow**. Using an *independent* clock to check a clock is a general technique.

**Check yourself**
- Why does `(CNT - start) & 0xFFFF` still work when CNT wraps from 65535 to 0?
- What is the longest delay this `delay_us` can do, and why?

### 12.3 The 1-Wire protocol (DS18B20)
**Concept:** all communication happens on **one data wire** (plus ground). The line idles **high** through a **4.7 kΩ pull-up resistor**. Anyone who wants to send a bit pulls the line **low** for a specific time. Nobody ever drives it high; the resistor does that. This is **open-drain**: a pin that can pull low or let go, but never drive high. It's why several devices can share one wire without two of them fighting (one driving high while another drives low would short out).

**Everything is timing.** The master starts every bit by pulling the line low:

| Action | Master does | Device / master samples |
|---|---|---|
| **Reset + presence** | Low for **480 µs**, then release | Device answers by pulling low for 60–240 µs. We sample at **70 µs** after release: low = a device is present. |
| **Write 1** | Low **6 µs**, release, wait 64 µs | |
| **Write 0** | Low **60 µs**, release, wait 10 µs | |
| **Read a bit** | Low **6 µs**, release, wait 9 µs, **sample at ~15 µs** | Device holds the line low for a 0 and lets it float high for a 1 |

Bytes go out **least significant bit first**.

**A transaction to read the temperature:**
1. Reset, and check for the presence pulse.
2. `0xCC` (**Skip ROM**: "I'm talking to whoever is on the wire", fine with one sensor).
3. `0x44` (**Convert T**): the sensor measures. **12-bit conversion takes up to 750 ms.**
4. Wait 750 ms.
5. Reset, `0xCC`, `0xBE` (**Read Scratchpad**), then read **9 bytes**.
6. Bytes 0–1 are the temperature, byte 8 is a **CRC**.

**The temperature format:** a signed 16-bit number in units of **1/16 °C = 0.0625 °C**. So raw `0x0191` = 401 × 0.0625 = 25.0625 °C. We compute `raw × 625` = units of 0.0001 °C, so no floating-point is needed. (Negative temperatures work automatically because it's a two's-complement `int16_t`.)

**The ROM code:** every DS18B20 has a unique 64-bit ID: 1 byte family code (**0x28** for DS18B20), 6 bytes serial number, 1 byte CRC. `0x33` (**Read ROM**) reads it. It only works with one device on the wire.

### 12.4 CRC: how we know the data is not corrupted
A **CRC** is a checksum computed from the data bytes using polynomial division. The sender appends the CRC byte. The receiver runs the CRC over *all* the bytes **including** the CRC byte: if nothing was corrupted, the result is **0**. The DS18B20 uses CRC-8 with polynomial x⁸ + x⁵ + x⁴ + 1. Noise on the wire, bad timing or a loose jumper make the CRC fail, so we *reject* the reading instead of showing a wrong temperature. In a controller that decides how hard to heat, a wrong temperature is dangerous, so never skip the CRC.

⚠️ **A CRC of all zeros is zero.** With nothing connected, our first version read all zeros and *passed* the check, and reported a "sensor at 0.0000 °C". Fixes: require the idle bus to read high before the reset pulse (proves a pull-up exists), and require family code 0x28.

**The general lesson: a check that can't fail proves nothing.** Always test the "nothing connected" and "sensor unplugged" cases on purpose.

📖 **DS18B20 datasheet**: the *1-Wire Signaling* section with timing diagrams, the *Memory* section (scratchpad layout), and the *CRC* section.
📖 **Analog Devices AN126**: *1-Wire Communication Through Software*.
🔧 **Try it:** unplug the sensor while the program runs. What does the output say? Then put your finger on the probe and watch the temperature rise.

**Check yourself**
- Why does the 1-Wire line need a pull-up resistor, and what happens without it?
- Why do we wait 750 ms between Convert T and Read Scratchpad?
- Raw scratchpad bytes are `91 01`. What is the temperature? (Answer: 0x0191 = 401, × 0.0625 = 25.0625 °C.)

---

## 13. Coming up: concepts for the next stages

These are short previews. Each one gets a full section when we reach its stage.

| Concept | Stage | One-line idea | Pre-read |
|---|---|---|---|
| **UART** | 3a | Sends bytes one bit at a time at an agreed speed (baud rate, e.g. 115200 bits/s). No clock wire, so both sides must agree on the timing. | RM0440 USART chapter: the "baud rate generation" formula |
| **Microsecond timers** | 3b | A hardware timer counting at 1 MHz gives precise µs delays for 1-Wire | RM0440 *Basic timers (TIM6/TIM7)* |
| **1-Wire protocol** | 3c–3e | One data wire plus a pull-up resistor. The master pulls the line low for precise times to send 0s and 1s, and the sensor answers the same way | **DS18B20 datasheet** (the timing diagrams) and **Analog Devices/Maxim AN126**, *1-Wire communication through software* |
| **CRC** | 3d | A checksum that detects corrupted data from the sensor | DS18B20 datasheet, CRC section |
| **Open-drain outputs** | 3c | The pin can pull low or let go, never drive high, so several devices can share one wire safely | RM0440 GPIO: output type |
| **PWM** | 4 | Switching power on and off very fast. The average power is the *duty cycle* (e.g. 40 % on) | RM0440 *Advanced-control timer (TIM1)*: PWM mode |
| **H-bridge** | 4 | Four switches let current flow through the load in *either* direction. For a Peltier, that means heating *or* cooling | DRV8871 datasheet: the "Bridge control" table |
| **Peltier effect** | 4 | Current through the module pumps heat from one side to the other. The hot side must always have a heatsink | TEC1-12703 datasheet |
| **I²C** | 4 | Two-wire bus (clock + data) with device addresses. The INA219 is at 0x40 | INA219 datasheet; RM0440 I2C chapter |
| **Step response / system model** | 4 | Apply a fixed power, record the temperature curve, fit gain + time constant + delay | Åström & Murray, *Feedback Systems* (free online), chapter 1 |
| **PID control** | 5 | Output = P·error + I·(accumulated error) + D·(rate of change) | Brett Beauregard, *Improving the Beginner's PID* (blog series) |
| **Interrupts & watchdog** | 5 | Respond to events without busy-waiting; auto-reset if the firmware hangs | PM0214 NVIC section; RM0440 IWDG |
| **PCB design** | 6 | Schematic → layout → Gerbers → fabrication | KiCad "Getting Started" docs; Phil's Lab (YouTube) |

---

## 14. Reading list

**Official documents** (from st.com, free). Use them as references to look things up.
| Doc | What it is | When to read |
|---|---|---|
| **RM0440** | STM32G4 reference manual: every peripheral and register | Every time we touch a new peripheral |
| **STM32G491xC/xE datasheet** | Pin-out, alternate functions, electrical limits | When choosing pins, and for voltage/current limits |
| **UM2505** | Nucleo-64 G4 board manual: LEDs, buttons, solder bridges, headers | Before wiring anything to the board |
| **PM0214** | Cortex-M4 programming manual: core, SysTick, NVIC, instructions | SysTick (now), interrupts (Stage 5) |
| **ES errata sheet for STM32G491** | Known silicon bugs | When something "impossible" happens |

**Books and guides** (in suggested order)
1. *Bare-metal programming guide*, cpq (GitHub): short, practical, very close to what we're doing.
2. *Making Embedded Systems*, Elecia White: design habits, debugging, how firmware is structured.
3. *The Definitive Guide to ARM Cortex-M3 and Cortex-M4 Processors*, Joseph Yiu: deep reference for the core.
4. *Feedback Systems*, Åström & Murray (free PDF): control theory, for Stages 4–5.
5. *Improving the Beginner's PID*, Brett Beauregard: practical PID code issues (windup, derivative kick).
6. *The Art of Electronics*, Horowitz & Hill: the electronics reference for any question about MOSFETs, pull-ups or decoupling.

**Component datasheets** (read the relevant pages before each stage): DS18B20, DRV8871, INA219, TEC1-12703.

---

## 15. Glossary

| Term | Meaning |
|---|---|
| **MCU** | Microcontroller: CPU + memory + peripherals on one chip |
| **Peripheral** | A hardware block inside the MCU (GPIO, timer, UART…) |
| **Register** | A 32-bit memory address that controls or reports a peripheral's state |
| **GPIO** | General-Purpose Input/Output pin |
| **RCC** | Reset and Clock Control: turns clocks on and off and sets their speed |
| **HSI** | High-Speed Internal oscillator, 16 MHz on the G4; the default clock after reset |
| **SysTick** | 24-bit timer built into the Cortex-M core |
| **SWD** | Serial Wire Debug: the 2-wire programming/debug interface |
| **ST-LINK** | ST's debugger/programmer, built into the Nucleo |
| **VCP** | Virtual COM Port: the ST-LINK's USB-to-UART bridge |
| **ELF** | Executable file format with code, addresses and debug symbols |
| **Linker script** | Tells the linker where flash and RAM are, and what goes where |
| **Vector table** | A table at the start of flash: initial stack pointer + addresses of the reset and interrupt handlers |
| **`volatile`** | C keyword: "always really read/write this; it can change outside the code" |
| **Read-modify-write** | Read a register, change some bits, write it back |
| **Busy-wait** | Looping until something happens, which blocks the CPU |
| **HAL / LL / CMSIS** | ST's high-level library / ST's low-level library / ARM's standard headers and core definitions |
| **Duty cycle** | Fraction of time a PWM signal is on |
| **Closed loop** | A control system that measures its output and corrects itself (the opposite is open loop) |

---

## 16. Knowledge status and open questions

This section is the source of truth for the knowledge assessment shown in **LEARN.html** (published at https://claude.ai/artifact/Y1xGEmS7EMfAMHLNMhk53Z). Statuses are based on evidence: my answers, work I've done myself, or explanations I've given. A concept appearing in the project doesn't count.

**Status key:** 🟢 Known · 🟡 Needs reinforcement · 🟠 Learning · 🔴 Prerequisite required / unverified · 🔵 Project-specific · ⚪ Optional / not needed yet

| Area | Status | Evidence |
|---|---|---|
| C pointers, structs, bitwise operators | 🟡 Needs reinforcement | My answer (2026-09-28): I know the basics but haven't mastered them. |
| Binary and hex ↔ decimal conversion | 🟢 Known | My answer (2026-09-28). |
| Hex as bit patterns, two's complement | 🟠 Learning | I know nothing beyond conversion. New module P2 (§17.2). |
| Ohm's law | 🟢 Known | My answer (2026-09-28). |
| Pull-up resistors | 🟠 Learning | Not covered in class, but already used in my circuit. New module P1 (§17.1). |
| MOSFET as a switch | 🔴 Prerequisite for Stage 4 | I don't know it yet. New module P3 (§17.3). |
| Capacitors (RC) and diodes | 🟡 Needs reinforcement | My answer (2026-10-04): covered in class; I want revision notes (Obsidian: RC Circuits and Capacitors, Diodes). |
| Network analysis (nodal, mesh, Thevenin) | 🟢 Known | My answer (2026-10-04): learned in class. |
| Breadboard connectivity | 🟠 Learning | Fixed the wiring correctly once told where to look; haven't yet diagnosed a fault unprompted. |
| Toolchain, boot sequence, memory-mapped I/O, clock gating, GPIO, SysTick, SWD read-back | 🟠 Learning | Introduced in Stages 0–3 with step-by-step guidance. Not yet done on my own. |
| LPUART, TIM6 timing, 1-Wire, CRC-8 | 🔵 Project-specific | Built, tested and debugged in Stage 3 with guidance. |
| Following a guided elimination-style debugging procedure | 🟢 Demonstrated | Worked through the multi-step Stage 3 wiring debug accurately across several turns. |
| Interrupts, watchdog, PWM, I²C, PID, PCB design | ⚪ Not needed yet | Future stages. |

### Answered questions
1. **C fundamentals:** basics of pointers, structs and bitwise operators, not mastered → 🟡. Modules 3–4 now build on this instead of starting from scratch.
2. **Number systems:** I can convert binary and hex to and from decimal, nothing beyond that → new module P2.
3. **Basic circuits:** I know Ohm's law; pull-ups haven't been covered in class → new module P1, flagged as a gap already in my circuit.
4. **MOSFETs:** I don't know how a MOSFET works as a switch → new module P3, a prerequisite for Stage 4.
5. **Capacitors and diodes (2026-10-04):** covered in class, but I want revision notes → 🟡. Written in the Obsidian vault (RC Circuits and Capacitors, Diodes).
6. **Network analysis (2026-10-04):** nodal, mesh and Thevenin learned in class → 🟢.

### Open questions
- **Quick check (optional):** in my own words, what does `GPIOA_MODER = (GPIOA_MODER & ~(3u << 20)) | (1u << 20);` do, and to which pin? A correct answer moves bit manipulation to 🟢.

### Study order
1. P1 Pull-up resistors, then Experiment 0 (measure the pull-up with Ohm's law).
2. P2 Hex as bit patterns and two's complement.
3. Modules 3–4 (§4, §5 above), then the quick check and Experiment 6 (make the firmware tell "no pull-up" apart from "no sensor").
4. P3 MOSFET as a switch, before Stage 4, then Experiment 7 (DRV8871 heat on paper).

Soldering practice can run alongside all of this.

### Debugging lessons so far (full case studies in LEARN.html §6)
- **False-positive sensor detection:** a floating pin reads low, and an all-zero payload passes CRC-8 by construction. Lesson: a check is only as good as its ability to fail, so test the input that would make it pass by accident.
- **Breadboard wiring fault:** isolated by testing the chain (MCU pin → breadboard net → resistor → probe) one link at a time with SWD register reads. Lesson: rule out the largest chunk first, and measure at every step instead of assuming.

---

## 17. Prerequisite modules

Added 2026-09-28 from my answers. The full versions, with diagrams, are in LEARN.html §4A. They're numbered in study order.

### 17.1 P1: Pull-up resistors and open-drain outputs
**Builds on:** Ohm's law (known). ⚠️ Already in my circuit: the 4.7 kΩ resistor on the 1-Wire line.
- A **floating** input (connected to nothing) has no defined voltage and reads randomly. A **pull-up** resistor from the line to 3.3 V holds it high unless something connects the line to ground.
- **Released:** I ≈ 0, so V across R = I·R ≈ 0 and the line ≈ 3.3 V, which reads 1. (Even 1 µA of leakage × 4.7 kΩ is only 4.7 mV.)
- **Pulled low:** I = 3.3 V ÷ 4.7 kΩ ≈ 0.70 mA, all 3.3 V is across R, and the line ≈ 0 V, which reads 0.
- **Open-drain:** a pin that can only close a switch to ground or let go. Nobody drives the line high, so the worst case is one device pulling low against the resistor (0.7 mA). Push-pull outputs fighting each other would be a near-short. That's why 1-Wire and I²C use open-drain with pull-ups.
- **Choosing the value:** 100 Ω → 33 mA when pulled low (too much). 1 MΩ → the line rises too slowly and noise pushes it around. 4.7 kΩ is the DS18B20 datasheet's value. The internal pull-up (about 40 kΩ, datasheet R_PU) is too weak for 1-Wire timing.
- **Thresholds** (typical STM32, confirm in the datasheet): below about 0.3·VDD ≈ 1.0 V reads 0; above about 0.7·VDD ≈ 2.3 V reads 1; in between is undefined.
- **Debug trick used in Stage 3:** turn on the internal pull-up over SWD. If the pin goes high, the line was floating (open circuit). If it stays low, something is actively holding it low.
- **Experiment 0:** measure the data line to GND and the voltage across the resistor in both states (DC volts only, never current mode), then compute I = V ÷ R.

### 17.2 P2: Hex as bit patterns, and two's complement
**Builds on:** hex ↔ decimal conversion (known).
- Each hex digit is exactly 4 bits (a nibble). Memorise 0–F ↔ 0000–1111.
- Bit *n* is in hex digit n ÷ 4 (counting from the right, starting at 0, ignoring the remainder), at position n mod 4, worth 1, 2, 4 or 8.
- **Project example:** `GPIOA_IDR` read `0x0000E02C` with the pull-up broken and `0x0000E42C` once fixed. Only the third digit from the right changed (0 → 4), so bit 10 set: PA10 went high.
- **AFRL = `0x0000CC00`:** 4 bits per pin, so each hex digit is one pin's alternate function. PA2 and PA3 are AF12 (C = 12), which is LPUART1.
- **Two's complement (`int16_t`):** if bit 15 is set, value = raw − 65,536. DS18B20 examples: `0x0191` = +25.0625 °C; `0xFF5E` = −162 → −10.125 °C; `0xFE6F` = −25.0625 °C; `0x0550` = +85 °C (power-on value).
- **The code:** `int16_t raw = (int16_t)((uint16_t)sp[1] << 8 | sp[0]);`. Without the `(int16_t)` cast, −10.125 °C would print as +4085.875 °C.
- **Debug clues:** exactly 85.0000 °C means the conversion never ran or the sensor reset (check the VDD wiring). About +4000 °C means the signed cast is missing. 0.0000 °C with nothing connected is the floating-bus case.
- **Exercise:** which bits are set in `LPUART1_ISR = 0x002000C0`? (21, 7, 6.) What is raw `0xFC90`? (−55 °C.)

### 17.3 P3: The MOSFET as a switch (before Stage 4)
**Builds on:** Ohm's law, P1, and capacitors and diodes (covered in class).
- **Why:** a GPIO gives 3.3 V and a few mA (absolute maximum about 20 mA per pin). The Peltier needs about 2 A at 12 V.
- **N-channel MOSFET:** gate, drain, source. V_GS ≈ 0 → off. V_GS well above the threshold → on, with drain to source acting as a small resistor, R_DS(on). The gate draws current only while switching, like a small capacitor.
- **Low-side switch:** +12 V → load → drain; source → GND; gate ← 100 Ω ← GPIO; 100 kΩ from gate to GND as a pull-down, which keeps it off while the MCU resets.
- **Power:** P = V·I and V = I·R, so P = I²·R. A 0.3 A fan through 0.05 Ω → 4.5 mW. The DRV8871 at 2 A with 0.565 Ω typical (high side + low side) → about 2.3 W, and more when hot. ⚠️ Stage 4 risk: measure the driver's temperature.
- **Common mistake:** V_GS(th) is where it *barely starts* to conduct, not where it is fully on. Check the V_GS that R_DS(on) is specified at; for 3.3 V drive it must be 3.3 V or lower ("logic-level").
- **Correction to PLAN.md:** the IRLZ44N's R_DS(on) is only guaranteed down to V_GS = 4 V, so it's marginal from 3.3 V. It typically works for a 0.3 A fan, but that isn't guaranteed. The AO3400 is specified at 2.5 V, but it's a SOT-23 surface-mount part that needs an adapter for a breadboard.
- **Inductive loads:** a fan motor needs a flyback diode across it, cathode toward +12 V, to absorb the spike at switch-off.
- **DRV8871:** to *use* it, I need the IN1/IN2 table, the current-limit resistor and the supply limits. To *understand* it, I need this module.

---

## 18. Circuit fundamentals in this project

Added 2026-10-04 at my request. The full notes, with worked answers, are in the Obsidian vault (`03 Projects/Peltier Temperature Controller/04 Concepts/Circuit Fundamentals/`).

| Fundamental | Where it shows up | Key number |
|---|---|---|
| Ohm's law 🟢 | Pull-up current; INA219 measures current as V ÷ 0.1 Ω | 3.3 V ÷ 4.7 kΩ = 0.70 mA; 2 A → 0.2 V across the shunt |
| Power, P = I²R 🟡 | DRV8871 heat; shunt heat; PWM wastes power on a Peltier (heating follows RMS current, pumping follows average) | 2.26 W at 2 A; 50 % duty doubles Joule heat for the same average current |
| KCL / KVL 🟢 | After the fuse, current splits between driver and fan, so the INA219 doesn't count the fan; KVL around the Peltier loop | Only ≈ 10.7 V reaches the Peltier at 2 A |
| Voltage divider 🟢 | How low a 1-Wire "low" is; why 100 Ω / 100 kΩ on a MOSFET gate; meter loading | Gate ≈ 3.297 V; a 10 MΩ meter on a 1 MΩ pull-up reads ≈ 3.0 V |
| Nodal analysis 🟢 | Solving the 1-Wire line node with leakage and a pulling device | Released 3.295 V; pulled low (100 Ω) ≈ 0.069 V |
| Mesh analysis 🟢 | Why the Peltier return mustn't share the Nucleo's ground wire | V_shift = R_g × (I₁ + I₂), e.g. 0.05 Ω × 2 A = 0.1 V |
| Thevenin / Norton 🟢 | What the Peltier "sees" (12 V behind ≈ 0.665 Ω); the 1-Wire bus as a source | Norton current of the bus = 0.70 mA |
| Grounding 🟠 | Why join the grounds at all (logic reference), and only at one point | — |
| RC circuits, capacitors 🟡 | Pull-up rise time (why 4.7 kΩ, not the ~40 kΩ internal pull-up); bulk-capacitor droop; the thermal model is a first-order RC | 4.7 kΩ × 1 nF crosses 2.3 V in ≈ 5.7 µs (9 µs budget); 40 kΩ needs ≈ 48 µs |
| Diodes 🟡 | Flyback diode across the fan (cathode to +12 V); LED drop; H-bridge body diodes | Series Schottky at 2 A ≈ 1 W loss |

---

## Changelog of this file
- **2026-10-04 (later):** Q5 and Q6 answered; statuses updated; RC and diode rows added to §18.
- **2026-10-04:** Added §18 (circuit fundamentals in this project) and open question Q6.
- **2026-09-28 (later):** Updated §16 with my calibration answers (C basics 🟡, hex conversion 🟢, Ohm's law 🟢, pull-ups and MOSFETs not yet known). Added §17 prerequisite modules P1–P3, open question Q5 and a study order.
- **2026-09-28:** Added §16 (knowledge status, open questions, debugging lessons). Created LEARN.html, a personalised HTML learning hub generated from this file, PLAN.md and PROGRESS.md.
- **2026-09-27 (later):** Added §12 (UART, microsecond timer, 1-Wire, CRC) for Stage 3.
- **2026-09-27:** Created. Covers Stages 0–2 (toolchain, reset sequence, memory-mapped I/O, bits, clocks, GPIO, SysTick, SWD verification, bare-metal vs HAL) and previews Stages 3–6.
