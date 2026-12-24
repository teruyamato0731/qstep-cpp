# Quantization cost probe

This standalone probe compares the three specific quantizers with the runtime
variant, without adding a benchmark dependency or changing the library target.
All methods use the same signed 16-bit code interval [-2048, 2047] and binary32
grid with step 1/256 and zero origin. Factories run outside the measurement.
The separately compiled wrappers prevent the caller from specializing the
runtime variant. Link-time optimization is deliberately disabled.

From the repository root using mise and the GCC 15 or Clang 22 profile:

```sh
mise run bench:speed
MISE_ENV=clang mise run bench:speed
# Correctness only, without timing (also used by CI).
mise run bench:speed -- --check
```

The three wrapper implementations are checked against all 4,096 exact grid
points, plus finite saturation for half the samples, before the timers start.
Each operation measures seven repetitions of 128 batches of 4,096 values in
permuted order and prints a median, minimum/maximum and checksum. It includes
function-call, loop and result-check overhead; it is not a cycle-accurate
measurement. `q --check` (or `scaled --check` / `range --check` for the dynamic
binary) runs only the correctness checks. CI checks those results, not timing.

## Initial host measurement

GCC 14.2.0, x86-64 Debian 13 cloud VM, Intel Xeon Platinum 8370C; exact
library revision `46fb2a7e6280b1a31661bf970e4b0b6b6f09cd27`. Example baseline
from one run, not a microcontroller benchmark:

| Method | Rule bytes | Wrapper object .text* bytes | .rodata* bytes | Encode median ns | Decode median ns | Saturating encode median ns |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Q | 20 | 372 | 36 | 9.43 | 3.26 | 6.33 |
| Scaled | 20 | 395 | 36 | 7.85 | 3.47 | 4.58 |
| Range | 24 | 379 | 24 | 6.58 | 4.14 | 4.34 |
| Dynamic (Q) | 28 | 983 | 36 | 13.46 | 4.73 | 5.52 |
| Dynamic (scaled) | 28 | same object | same object | 15.74 | 5.33 | 10.62 |
| Dynamic (range) | 28 | same object | same object | 12.51 | 7.15 | 7.81 |

The dynamic object includes all three alternatives, so it uses more code and
slightly more rule storage. These are sums of relocatable object sections with
the indicated prefixes, excluding unwind data, executable startup, and
factory construction. They are not final linked flash or RAM sizes.
The repeated timing samples were noisy (e.g. Q encode 6.74–10.28 ns and
dynamic range encode 6.04–14.13 ns), so they are only a rough baseline.
Do not conclude one specific quantizer is faster based on these measurements.
Prefer a specific quantizer when the method is known at compile time.

To measure code size for a microcontroller, compile only `probe.cpp` with
your actual cross compiler, CPU/FPU flags and `-Os` or `-O2` and inspect its
object/map; the timing program is host-only. No ARM toolchain or hardware
was measured in the initial host experiment. The link-only probe below
includes compiler runtime helpers; measuring actual STM32 flash and
execution costs still requires a real firmware and target hardware.

## Cortex-M cross-compilation

For a reproducible measurement of the `.text*`, `.rodata*`, `.data*` and
`.bss*` sections of the same conversion wrappers, run:

```sh
# Ubuntu 26.04 package toolchain (compiler and target headers/libraries).
sudo apt install --no-install-recommends gcc-arm-none-eabi \
  libstdc++-arm-none-eabi-dev libnewlib-arm-none-eabi
mise run bench:size
```

The script builds for Cortex-M0+ (software floating point) and Cortex-M4F
(single-precision hard float), at `-Os` and `-O2`, with no exceptions or RTTI.
It also builds representative C++23 constexpr contracts on both targets.
`QSTEP_ARM` output columns are target, optimization, method, text, rodata,
data and bss bytes. Unresolved helper symbols are printed; libgcc soft-float
helpers can add code at link time. The object sections do not include those
helpers or the final firmware's other code, and are not linked flash usage
or hardware latency. No device execution is performed.

The same task also prints `QSTEP_ARM_LINK` rows for a minimal caller and
conversion wrappers linked with `-nostdlib`, explicitly selected newlib and libgcc, and section
garbage collection. This verifies that the checked operations can link without
libstdc++, allocation, exception or RTTI runtime helpers. The dynamic caller
may require `memcpy` for copying its variant; the compiler may introduce
this dependency even without an explicit library call. The linked figures
include the caller and selected C/compiler runtime helpers; other ELF sections such as
unwind metadata are not included. The entry symbol is not an MCU reset
handler, so the ELF is not bootable firmware. No device execution or final
firmware size is claimed.


### Initial ARM measurement

[CI run 51298077287](https://github.com/teruyamato0731/qstep-cpp/actions/runs/51298077287),
Ubuntu 26.04 AMD64 runner; `arm-none-eabi-g++` 14.2.1 (20241119),
`gcc-arm-none-eabi=15:14.2.rel1-1`,
`libstdc++-arm-none-eabi-dev=15:14.2.rel1-1+29`,
`libnewlib-arm-none-eabi=4.6.0.20260123-1`.
All constexpr checks passed on both target configurations. Wrapper object
`.text*` totals in bytes:

| CPU/optimization | Q-format | Scaled | Range | Dynamic |
| --- | ---: | ---: | ---: | ---: |
| Cortex-M0+ / `-Os` | 408 | 428 | 428 | 1114 |
| Cortex-M0+ / `-O2` | 676 | 708 | 700 | 1816 |
| Cortex-M4F / `-Os` | 364 | 392 | 368 | 972 |
| Cortex-M4F / `-O2` | 628 | 648 | 604 | 1620 |

All probes had zero separate `.rodata*`, `.data*` and `.bss*` sections;
any literal pools inside text sections are included in the reported totals.
The M0+ objects reference `__aeabi_*` software floating-point helpers; these
are not included in the object sizes, while no unresolved symbols were
observed in the M4F probes. No allocation/exception/RTTI helper references
were observed in this comparison. This is compile-only verification,
not a linked firmware-size measurement or runtime hardware test. Dynamic
supports all three methods and has the expected code-size cost; choose a
specific method when known at compile time.

### Linked ARM measurement

[CI run 51466426990](https://github.com/teruyamato0731/qstep-cpp/actions/runs/51466426990),
ARM GCC 14.2.1. All 16 target/optimization/method combinations linked with
newlib and libgcc; no unresolved, allocation, exception or RTTI helper
symbols were detected. Linked `.text*` totals (bytes, including the minimal
caller and selected compiler/C runtime helpers):

| CPU/optimization | Q-format | Scaled | Range | Dynamic |
| --- | ---: | ---: | ---: | ---: |
| Cortex-M0+ / `-Os` | 4276 | 4852 | 4856 | 5788 |
| Cortex-M0+ / `-O2` | 4548 | 5136 | 5132 | 6508 |
| Cortex-M4F / `-Os` | 540 | 568 | 548 | 1232 |
| Cortex-M4F / `-O2` | 812 | 832 | 788 | 1904 |

The linked `.rodata*` totals were 24/148/152/200 bytes on M0+ and
24/24/28/76 bytes on M4F (Q/scaled/range/dynamic respectively), at both
optimization levels. No separate `.data*` or `.bss*` bytes were reported.
The software floating-point helpers account for much of the larger M0+
probe. Existing firmware may already link some of these helpers, so these
numbers are not the incremental flash cost in a particular application.
