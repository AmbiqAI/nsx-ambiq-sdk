/**
 * @file nsx_system_platform.c
 * @brief Apollo4-family platform backend for nsx_system.h.
 *
 * Covers: Apollo4P, Apollo4L (Apollo4B shares the same HAL).
 * Key differences from Apollo5 family:
 *   - Unified cache (am_hal_cachectrl_config/enable)
 *   - No CPDLP, no SpotManager
 *   - Has DCU (am_hal_dcu_update) — needed for ITM/SWO
 *   - am_hal_pwrctrl_mcu_mode_select() with 2 levels (LP/HP)
 *   - BSP helper am_bsp_itm_printf_enable() handles DCU + ITM
 *   - DAXI line buffers in front of SSRAM, extended SRAM and MSPI data
 */

#include "nsx_system.h"
#include "nsx_performance_internal.h"
#include "am_bsp.h"
#include "am_mcu_apollo.h"
#include "am_util.h"

/* ===================================================================
 * nsx_platform_daxi_init — DAXI read buffering for SSRAM data
 *
 * Data reads from SSRAM, extended SRAM and MSPI apertures go through the
 * DAXI line buffers (16 bytes each). After nsx_core_init() alone, 4 buffers
 * are enabled, so a loop that reads more than 4 SSRAM regions at once evicts
 * its own lines. am_hal_pwrctrl_low_power_init() (called by am_bsp_low_power_init())
 * enables 32 buffers but ages unused shared lines out after a few cycles,
 * which removes read reuse. NSX enables 32 buffers and ages unused shared
 * lines out after 1024 to 3072 cycles: as fast as no ageing on measured
 * kernels, while still bounding how long a stale line survives.
 *
 * Keep in step with nsx_power_configure_daxi() in nsx-power.
 * =================================================================== */

static uint32_t nsx_platform_daxi_init(void) {
    const am_hal_daxi_config_t daxi = {
        .bDaxiPassThrough = false,
        .bAgingSEnabled = true,
        .eAgingCounter = AM_HAL_DAXI_CONFIG_AGING_1024,
        .eNumBuf = AM_HAL_DAXI_CONFIG_NUMBUF_32,
        .eNumFreeBuf = AM_HAL_DAXI_CONFIG_NUMFREEBUF_3,
    };
    return am_hal_daxi_config(&daxi);
}

/* ===================================================================
 * nsx_platform_hw_init — full BSP low-power init
 * =================================================================== */

uint32_t nsx_platform_hw_init(void) {
    am_bsp_low_power_init();
    return nsx_platform_daxi_init();
}

/* ===================================================================
 * nsx_platform_minimal_hw_init — lightweight init for Apollo4
 *
 * Apollo4 doesn't need CPDLP or SpotManager.  Enable caching,
 * DAXI read buffering and FPU.
 * =================================================================== */

uint32_t nsx_platform_minimal_hw_init(void) {
    /* Enable cache with default config (unified on Apollo4) */
    uint32_t status = am_hal_cachectrl_config(&am_hal_cachectrl_defaults);
    if (status != 0) return status;
    status = am_hal_cachectrl_enable();
    if (status != 0) return status;
    status = nsx_platform_daxi_init();
    if (status != 0) return status;

    /* FPU */
    am_hal_sysctrl_fpu_enable();
    am_hal_sysctrl_fpu_stacking_enable(true);

    return 0;
}

/* ===================================================================
 * nsx_platform_set_perf_mode — LP / HP on Apollo4
 * =================================================================== */

uint32_t nsx_platform_set_perf_mode(nsx_perf_mode_e mode) {
    return nsx_performance_select(mode);
}

/* ===================================================================
 * nsx_platform_spot_mgr_profile — no-op on Apollo4
 * =================================================================== */

uint32_t nsx_platform_spot_mgr_profile(void) {
    return 0;
}

/* ===================================================================
 * nsx_platform_debug_init — ITM/SWO setup for Apollo4
 *
 * Apollo4 has a DCU gate but the BSP helper handles it:
 *   am_bsp_itm_printf_enable() internally does:
 *     - Power OTP + Crypto
 *     - am_hal_dcu_update() for debug bits
 *     - TPIU + ITM enable
 *     - SWO pin config
 *     - printf backend
 * =================================================================== */

uint32_t nsx_platform_debug_init(const nsx_debug_config_t *cfg) {
    if (cfg == NULL) return 0;

    if (cfg->transport == NSX_DEBUG_ITM) {
        return am_bsp_itm_printf_enable();
    } else if (cfg->transport == NSX_DEBUG_UART) {
        return am_bsp_uart_printf_enable();
    }

    return 0;
}

uint32_t nsx_platform_debug_disable(nsx_debug_transport_e transport) {
    if (transport == NSX_DEBUG_ITM) am_bsp_itm_printf_disable();
    else if (transport == NSX_DEBUG_UART) am_bsp_uart_printf_disable();
    return 0; /* BSP disable helpers do not expose status. */
}
