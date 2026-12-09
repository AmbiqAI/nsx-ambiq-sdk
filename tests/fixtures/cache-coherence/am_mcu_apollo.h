#pragma once
#include <stdbool.h>
#include <stdint.h>

/* Host stand-ins for the HAL cache calls that nsx_cache.c makes. */
typedef struct am_hal_cachectrl_config_t am_hal_cachectrl_config_t;
extern const am_hal_cachectrl_config_t am_hal_cachectrl_defaults;
uint32_t am_hal_cachectrl_config(const am_hal_cachectrl_config_t *cfg);
uint32_t am_hal_cachectrl_enable(void);
uint32_t am_hal_cachectrl_disable(void);

#if defined(AM_PART_APOLLO4P) || defined(AM_PART_APOLLO4L)
/* Copied from the Apollo4 am_hal_cachectrl.h and am_hal_sysctrl.h;
 * tests/test_cache_coherence.py checks that both still match the SDK. */
typedef enum
{
    AM_HAL_DAXI_CONTROL_INVALIDATE,
    AM_HAL_DAXI_CONTROL_FLUSH,
    AM_HAL_DAXI_CONTROL_DISABLE,
    AM_HAL_DAXI_CONTROL_ENABLE
} am_hal_daxi_control_e;
uint32_t am_hal_daxi_control(am_hal_daxi_control_e eControl, void *pArgs);
#define am_hal_sysctrl_bus_write_flush()                                \
    am_hal_daxi_control(AM_HAL_DAXI_CONTROL_FLUSH, 0)
#elif defined(AM_PART_APOLLO3P)
uint32_t am_hal_sysctrl_bus_write_flush(void);
#elif defined(AM_PART_APOLLO510)
typedef struct am_hal_cachectrl_range_t am_hal_cachectrl_range_t;
uint32_t am_hal_cachectrl_icache_enable(void);
uint32_t am_hal_cachectrl_icache_disable(void);
uint32_t am_hal_cachectrl_dcache_enable(bool bClean);
uint32_t am_hal_cachectrl_dcache_disable(void);
uint32_t am_hal_cachectrl_dcache_invalidate(am_hal_cachectrl_range_t *pRange, bool bClean);
uint32_t am_hal_cachectrl_dcache_clean(am_hal_cachectrl_range_t *pRange);
#endif
