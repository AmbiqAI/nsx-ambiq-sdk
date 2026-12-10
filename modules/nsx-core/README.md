# nsx-core

`nsx-core` provides the common runtime foundation used by bare-metal NSX
applications. It is composed of **cohesive sub-libraries**, each owning a single
concern, with a backward-compatible `nsx::core` umbrella that links them all.

## Sub-libraries

| CMake target | Concern | Sources / headers | Depends on |
|--------------|---------|-------------------|------------|
| `nsx::compiler` | Toolchain-portability macros (header-only) | `nsx_compiler.h` | — |
| `nsx::util` | Byte ring buffer + safe-memcpy helpers | `nsx_ring_buffer.{h,c}` | `soc_hal` |
| `nsx::mem` | Memory-placement macros + I/D cache control | `nsx_mem.h`, `nsx_cache.c` | `compiler`, `soc_hal` |
| `nsx::core_lifecycle` | Runtime init + API versioning (the real "core") | `nsx_core.h`, `nsx_core_lifecycle.c` | `compiler`, `soc_hal` |
| `nsx::runtime` | printf / delay / interrupt / debug shims | `nsx_core.h`, `nsx_core_portable.c` | `core_lifecycle`, `system`, `soc_hal` |
| `nsx::system` | System bring-up + per-SoC backend + newlib retarget/heap | `nsx_system.{h,c}`, `nsx_system_platform.c`, `nsx_retarget.c`, `sbrk.c` | `core_lifecycle`, `mem`, `soc_hal` |
| `nsx::presets` | Opinionated, opt-in system presets (not in the umbrella) | `nsx_presets.{h,c}` | `core_includes` |
| `nsx::core` | **Umbrella** over all of the above (backward compatible) | — | all sub-libraries |

New code may depend on the precise sub-library it needs (e.g. `nsx::util` for
just the ring buffer, with no system/BSP surface). Existing consumers that link
`nsx::core` continue to get the full surface unchanged.

## Headers

| Header | Purpose |
|--------|---------|
| `nsx_compiler.h` | Compiler-attribute portability (GCC / armclang / ATfE / IAR) |
| `nsx_core.h` | `nsx_*` runtime helpers (printf, low-power debug output, delay, interrupt control) plus the core lifecycle API (`nsx_core_init` — must be called first) |
| `nsx_ring_buffer.h` | Byte-oriented ring buffer with interrupt-safe push/pop operations |
| `nsx_system.h` | Modular system init: composable startup building blocks and documentation of boot sequence / gotchas |
| `nsx_presets.h` | Opinionated, opt-in system presets (`nsx_system_development` / `_inference` / `_minimal`); link `nsx::presets` |
| `nsx_mem.h` | Portable memory-placement macros (`NSX_MEM_SRAM`, `NSX_MEM_FAST_CODE`, etc.) and cache helpers (`nsx_cache_enable()`, `nsx_cache_flush()`) |

## Optional BSP debug transports

The SDK's opt-in BSP contract v2 supports Apollo330P and Apollo510 core consumers.
Set `NSX_BSP_CONTRACT_REQUIRED=2` before adding the BSP, include
`cmake/nsx_bsp_contract.cmake`, create a concrete provider target and register it:

```cmake
nsx_register_bsp(TARGET my_bsp CONTRACT 2 DEBUG_ITM 1 DEBUG_UART 0)
```

The target supplies its include directories/libraries and links the board flags and
HAL. Add HAL first, then BSP, then SoC HAL and core. The helper creates `nsx::bsp`;
only one provider is allowed. Both capability values must be literal `0` or `1`.
The SDK independently checks the selected `NSX_SOC_SKEW`; a provider declaration
cannot enable v2 on an unqualified family. Consumers read target properties, not
cached global capability values. Existing built-in BSPs default to v1; the two
qualified built-ins can explicitly opt into v2 with both transports available.

The bounded provider header `am_bsp.h` declares `void am_bsp_low_power_init(void)`.
UART support additionally requires `int32_t am_bsp_uart_printf_enable(void)` and
`void am_bsp_uart_printf_disable(void)`. SWO support requires `AM_BSP_GPIO_ITM_SWO`
and `extern am_hal_gpio_pincfg_t g_AM_BSP_GPIO_ITM_SWO`, with explicit HAL type
includes and C++ linkage guards as appropriate. SWO configuration must be valid
before full board initialization. Disabled transports need none of these optional
symbols. The void board-init function cannot report failure and remains responsible
for real board prerequisites; successful host builds do not qualify physical wiring.

An unsupported transport returns `NSX_STATUS_INVALID_CONFIG` before suspending a
working backend or changing sticky hardware-error state. NULL/NONE remain no-ops.
Legacy void convenience APIs preserve their signatures and cannot report rejection;
use `nsx_debug_init()` when the caller needs a status. Hardware-error handling and
single-attempt startup coordination otherwise retain their existing behavior.

The SDK provides this CMake/runtime contract. For registry-managed apps,
neuralspotx 0.9.6 and newer resolve, vendor and lock the selected BSP provider
and check its provenance. Sensor/peripheral drivers
and actual board initialization remain outside this core contract.

## nsx_system Quick Start

On AP3/3P, AP4P/L, AP510/B/5A/5B and AP330P/510L, choose one startup entry point per reset:
`nsx_system_init()`, `nsx_power_configure()`, `nsx_hw_init()`, or
`nsx_minimal_hw_init()`. The latter two support staged initialization followed
by cache, debug, performance and driver operations. Do not follow one with a
second startup entry point. A valid repeated or re-entrant request returns
`NSX_STATUS_STARTUP_REJECTED` before hardware effects, including after a failed
startup. Correcting an input-validation error is allowed. `skip_bsp_init` still
selects minimal initialization; it consumes startup ownership without claiming
that BSP initialization ran. Other families retain existing behavior.

The shared guard belongs to `nsx::system`, independently of the core runtime
initialized flag. Calls directly into HAL/BSP bypass it and remain the caller's
sequencing responsibility. BSP-internal failures hidden by its void interface
cannot be reported by this guard. Run startup from foreground before drivers or
interrupt-driven application activity; only ownership transitions mask interrupts.

```c
#include "nsx_system.h"

int main(void) {
    // Full board baseline, cache requested, LOW performance, ITM output.
    nsx_system_config_t cfg = {
        .perf_mode = NSX_PERF_LOW,
        .enable_cache = true,
        .debug = {.transport = NSX_DEBUG_ITM},
    };
    if (nsx_system_init(&cfg) != NSX_STATUS_SUCCESS) {
        return 1; // Application owns its startup-failure policy.
    }

    nsx_printf("Hello from NSX\n");
}
```

Three opt-in presets (include `nsx_presets.h` and link `nsx::presets`):

| Preset | Perf | Cache | Debug | SpotMgr | BSP init |
|--------|------|-------|-------|---------|----------|
| `nsx_system_development` | HIGH | yes | ITM | yes | yes |
| `nsx_system_inference` | HIGH | yes | none | yes | yes |
| `nsx_system_minimal` | LOW | no | none | no | skip |

Zero-initialized configuration selects the full BSP path, LOW performance and
no explicit cache/debug/profile request. The BSP can itself enable caches or
change peripheral state. The minimal path enables cache/FPU on AP3/AP4, and
CPDLP/SpotManager/FPU on Apollo5-class parts. Consequently `enable_cache=false`
is not a cache-disable guarantee, and minimal startup is not a substitute for
board regulator/clock prerequisites. `enable_sram` is reserved and ignored.

`nsx_set_perf_mode()` uses family-specific meanings: AP3/3P selects normal
24/48 MHz or burst 96 MHz; AP4 and AP510 map MEDIUM/HIGH to the same HP mode; AP330P/510L map them
to HP1/HP2. AP3/3P, AP4 silicon and AP510/B/AP330P/510L share selection with `nsx-power`
and publish `SystemCoreClock` only after HAL success and hardware ACK/mode
verification. Errors retain the previous publication but do not roll back
hardware. Callers own serialized access, SysTick/RTOS reloads and cached timing
conversions. The two public enums have different layouts; do not cast between
them. AP2, AT110 and AP4 FPGA publication behavior is unchanged.

`nsx_debug_init(NULL)` and `NSX_DEBUG_NONE` are no-ops, including when a transport
is already active. Full BSP startup still releases active NSX debug first.
Successful system/debug setup and legacy printf-enable wrappers share transport
state; repeated enable of the active transport does not reconfigure hardware.
Checked setup errors stop later operations without rolling back completed work.
Void/nonreturning vendor helpers do not become checked or bounded by this API.

The startup contract tests execute the real lifecycle, coordinator, debug state,
printf wrappers and selected family backend with controlled HAL responses.
They cover full/minimal and staged composition, debug/performance ordering,
legacy mode mappings and failures. These are host control-flow checks; existing
real-header builds and board smokes provide separate target evidence. AP3/3P
system and power selectors now share normal/burst behavior; see
[CPU clock contracts](../../docs/core-clock.md). The shared startup guard now
also covers the Apollo5-class parts listed above. AP2/Atomiq110 are unchanged.

Or call individual building blocks for fine-grained control — see the
header's "Recommended Initialization Order" section.

## Platform Backends

`nsx_system` is split into a platform-independent sequencing layer
(`src/nsx_system.c`) and per-SoC backends:

| Backend directory | SoCs covered |
|-------------------|--------------|
| `src/apollo3p/` | Apollo3, Apollo3P |
| `src/apollo4p/` | Apollo4P, Apollo4L |
| `src/apollo510/` | Apollo510, Apollo510B, Apollo510L, Apollo5A, Apollo5B, Apollo330P |

CMake selects the correct backend via `NSX_SOC_FAMILY`.

## nsx_mem Memory Placement

```c
NSX_MEM_SRAM_BSS alignas(16) uint8_t arena[65536];  // shared SRAM, zeroed
NSX_MEM_SRAM     const uint8_t weights[] = {...};    // shared SRAM, from NVM
NSX_MEM_FAST_CODE void hot_isr(void) { ... }         // ITCM (AP510) / DTCM (AP510L/AP330P)
```

Macros degrade gracefully on simpler SoCs (fall back to default sections).

The legacy `AM_SHARED_RW` spelling matches the selected HAL's definition on
shared-SRAM targets, regardless of whether `nsx_mem.h` or `am_mcu_apollo.h` is
included first. Link `nsx::mem` to receive the HAL headers and compiler selectors;
manual builds must supply the same HAL include paths and `gcc` (GCC/ATfE) or
`keil6` (ArmClang) definition. New code should prefer `NSX_MEM_SRAM`.


`nsx_mem.h` also exposes lightweight cache helpers for common portable flows:

- `nsx_cache_enable()` / `nsx_cache_disable()` for turning cache on or off.
- Guarantee-named coherence helpers that say *what* they promise rather than
  the overloaded word "flush". Each is gated by an `NSX_CACHE_HAS_*` capability
  macro and returns `NSX_CACHE_UNSUPPORTED` where the target cannot honor it:
  - `nsx_cache_publish_writes()` — make prior CPU writes visible to other bus
    masters (device → host/DMA).
  - `nsx_cache_invalidate_observed_data()` — discard stale CPU copies so the
    next read observes external writes (host/DMA → device). On Apollo5-class
    parts it also writes back every dirty line first.
  - `nsx_cache_sync_shared_data()` — conservative bidirectional sync point for a
    shared buffer.
- `nsx_cache_flush()` is retained as a backward-compatible alias of
  `nsx_cache_publish_writes()`.

Capability matrix (✓ = honored, — = reports `NSX_CACHE_UNSUPPORTED`):

| Family | enable/disable | publish_writes | invalidate_observed | sync_shared | Underlying primitive |
| --- | :---: | :---: | :---: | :---: | --- |
| Apollo2 | ✓ | — | — | — | enable/disable only; no public bus-flush |
| Apollo3 / 3P | ✓ | ✓ | — | — | `am_hal_sysctrl_bus_write_flush()` (SYNC_READ) |
| Apollo4 / 4L / 4P | ✓ | ✓ | ✓ | ✓ | DAXI line buffers: flush (+invalidate), invalidate |
| Apollo5xx / 330P / 510L | ✓ | ✓ | ✓ | ✓ | split D-cache: publish `clean`; invalidate and sync `clean+invalidate` |

`invalidate_observed_data` is honored on Apollo5-class parts, which have a CPU
data cache, and on Apollo4, whose DAXI line buffers hold read data for SSRAM,
extended SRAM and MSPI apertures (TCM and MRAM bypass them). Call it before
reading SSRAM that a DMA or another bus master wrote. On Apollo2/3 data memory
is not CPU read-cached, so that guarantee reports unsupported rather than
pretending to act.

On Apollo4, a DMA buffer in SSRAM, extended SRAM or an MSPI aperture needs
these steps:

- **Transmit** (memory to peripheral): call `nsx_cache_publish_writes()` after
  the CPU's last write and before starting the transfer.
- **Receive** (peripheral to memory):
  1. Call `nsx_cache_publish_writes()` before starting the transfer if the CPU
     has written the buffer, for example to fill or clear it. DAXI invalidate
     drops only clean lines and leaves buffered CPU writes in place, so
     invalidating alone is not enough.
  2. Do not write the buffer from the CPU while the transfer runs. Align the
     buffer to 16 bytes (one DAXI line) and pad it to whole lines: a CPU write
     to other data in a shared line leaves that line modified, invalidate does
     not drop it, and the CPU can then read stale data for the buffer's bytes
     in it.
  3. Call `nsx_cache_invalidate_observed_data()` after the transfer completes
     and before reading the data.

Some AmbiqSuite drivers perform part of this internally. Code that starts DMA
itself, or reads a DMA buffer directly, must do it.

On Apollo5-class parts the same steps apply, with the buffer aligned to
32-byte cache lines and padded to whole lines, so no other data shares a line
with it. There `nsx_cache_invalidate_observed_data()` cleans the whole D-cache
before invalidating it, because the cache is write-back and a plain invalidate
would also discard CPU writes not yet in memory. It costs the same as
`nsx_cache_sync_shared_data()`. Because of the clean:

- Step 1 is required: a dirty line left in the buffer would be written back
  over the received data.
- Steps 1 and 2 must hold for every receive buffer with a transfer still in
  flight, not only the one being completed, because the clean writes back
  their dirty lines too.

Through NSX 5.2.33 it invalidated without cleaning and so discarded every
dirty line in the D-cache; code that must run correctly on those releases
should call `nsx_cache_sync_shared_data()` in step 3 instead.

The [nsx-psram README](../nsx-psram/README.md) covers the related case of DMA
through the XIP alias.

On Apollo4, `nsx_hw_init()`, `nsx_minimal_hw_init()` and `nsx_system_init()`
enable 32 DAXI buffers, with unused shared lines aged out after 1024 to 3072
cycles; `nsx_power_configure()` applies the same setting. Without it, two
other settings are common. `nsx_core_init()` alone leaves 4 buffers, which
slows any loop that reads more than 4 SSRAM regions at once. The AmbiqSuite
default that `am_bsp_low_power_init()` applies ages unused lines out within a
few cycles, which removes read reuse from the buffers.

These helpers maintain data only; none of them touch the instruction cache.

Callers can branch at compile time on the capability macros
(`NSX_CACHE_HAS_PUBLISH_WRITES`, `NSX_CACHE_HAS_INVALIDATE_OBSERVED`,
`NSX_CACHE_HAS_SYNC_SHARED`, `NSX_CACHE_HAS_EXPLICIT_DCACHE`) or at run time on
the `NSX_CACHE_UNSUPPORTED` return code. `NSX_CACHE_HAS_EXPLICIT_DCACHE` marks
parts with explicit data-cache clean/invalidate semantics and is reserved for a
future address-range maintenance API; the current helpers operate on the whole
cache only.

## Toolchains

`nsx-core` is built and validated with the staged R5 toolchains:

| Toolchain | Notes |
|---|---|
| `arm-none-eabi-gcc` (GCC 14.3+) | Reference toolchain |
| `clang` / ATfE (Arm Toolchain for Embedded 22.1+) | GCC-compatible front-end |

Compiler detection lives in `includes-api/nsx_compiler.h` — it normalizes
intrinsics, attributes, and inline-assembly differences so consumers don't need
their own ifdef ladders.

## Dependencies

- `nsx-cmsis-core` — CMSIS-6 core headers used by `nsx_system.c` and the
  per-SoC platform backends.
- The `nsx-ambiqsuite` SDK provider for `am_hal_*` and the system init source.

This repo is CMake-first. CMake descriptors define the module contract.
