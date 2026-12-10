/**
 * @file nsx_cache.c
 * @brief I/D cache control and coherence helpers for the nsx-mem subsystem.
 *
 * Provides lightweight cache enable/disable (no full nsx-power teardown) plus
 * guarantee-named coherence helpers (publish writes / invalidate observed data
 * / sync shared data). Each guarantee is gated by an NSX_CACHE_HAS_* capability
 * macro and returns NSX_CACHE_UNSUPPORTED where the family cannot honor it.
 * Apollo2/3/4 expose a unified controller; Apollo5-family parts expose split
 * I/D cache control with explicit clean/invalidate. Declared in nsx_mem.h.
 */

#include <stddef.h>

#include "nsx_mem.h"

#include "am_mcu_apollo.h"

uint32_t nsx_cache_enable(void)
{
#if defined(AM_PART_APOLLO2)
    am_hal_cachectrl_enable(&am_hal_cachectrl_defaults);
    return 0;
#elif defined(AM_PART_APOLLO3) || defined(AM_PART_APOLLO3P)
    am_hal_cachectrl_config(&am_hal_cachectrl_defaults);
    am_hal_cachectrl_enable();
    return 0;
#elif defined(AM_PART_APOLLO510) || defined(AM_PART_APOLLO510B) || \
    defined(AM_PART_APOLLO5A) || defined(AM_PART_APOLLO5B) || \
    defined(AM_PART_APOLLO510L) || defined(AM_PART_APOLLO330P) || \
    defined(AM_PART_ATOMIQ110)
    uint32_t status = am_hal_cachectrl_icache_enable();
    if (status != 0) {
        return status;
    }
    return am_hal_cachectrl_dcache_enable(true);
#elif defined(AM_PART_APOLLO4P) || defined(AM_PART_APOLLO4L) || defined(AM_PART_APOLLO4)
    am_hal_cachectrl_config(&am_hal_cachectrl_defaults);
    am_hal_cachectrl_enable();
    return 0;
#else
    return 0;
#endif
}

void nsx_cache_disable(void)
{
#if defined(AM_PART_APOLLO2) || defined(AM_PART_APOLLO3) || defined(AM_PART_APOLLO3P)
    am_hal_cachectrl_disable();
#elif defined(AM_PART_APOLLO510) || defined(AM_PART_APOLLO510B) || \
    defined(AM_PART_APOLLO5A) || defined(AM_PART_APOLLO5B) || \
    defined(AM_PART_APOLLO510L) || defined(AM_PART_APOLLO330P) || \
    defined(AM_PART_ATOMIQ110)
    am_hal_cachectrl_dcache_disable();
    am_hal_cachectrl_icache_disable();
#elif defined(AM_PART_APOLLO4P) || defined(AM_PART_APOLLO4L) || defined(AM_PART_APOLLO4)
    am_hal_cachectrl_disable();
#endif
}

uint32_t nsx_cache_flush(void)
{
    /*
     * Backward-compatible alias of nsx_cache_publish_writes(). Retains the
     * historical no-op-returns-success contract on parts without a public
     * bus-flush primitive (e.g. Apollo2).
     */
#if NSX_CACHE_HAS_PUBLISH_WRITES
    return nsx_cache_publish_writes();
#else
    return 0;
#endif
}

uint32_t nsx_cache_publish_writes(void)
{
    /* Make prior CPU writes visible to other bus masters (device -> host). */
#if defined(AM_PART_APOLLO510) || defined(AM_PART_APOLLO510B) || \
    defined(AM_PART_APOLLO5A) || defined(AM_PART_APOLLO5B) || \
    defined(AM_PART_APOLLO510L) || defined(AM_PART_APOLLO330P) || \
    defined(AM_PART_ATOMIQ110)
    return am_hal_cachectrl_dcache_clean(NULL);
#elif defined(AM_PART_APOLLO4P) || defined(AM_PART_APOLLO4L) || defined(AM_PART_APOLLO4)
    /* DAXI flush drains (and invalidates) the deep write buffer. */
    return am_hal_sysctrl_bus_write_flush();
#elif defined(AM_PART_APOLLO3) || defined(AM_PART_APOLLO3P)
    /* SYNC_READ drains buffered writes; the read value carries no status. */
    (void)am_hal_sysctrl_bus_write_flush();
    return 0;
#else
    return NSX_CACHE_UNSUPPORTED;
#endif
}

uint32_t nsx_cache_invalidate_observed_data(void)
{
    /*
     * Discard stale CPU copies so the next read observes external writes
     * (host/DMA -> device). AP5-class parts clean and invalidate the whole
     * data cache: it is write-back, so a plain whole-cache invalidate would
     * also discard every dirty line, wherever it belongs. The clean is safe
     * when every receive buffer in flight follows the steps in nsx_mem.h.
     * AP4 invalidates the DAXI line buffers, which hold read data for SSRAM,
     * extended SRAM and MSPI apertures. AP2/AP3 data memory is not CPU
     * read-cached, so the guarantee is unsupported there.
     */
#if defined(AM_PART_APOLLO510) || defined(AM_PART_APOLLO510B) || \
    defined(AM_PART_APOLLO5A) || defined(AM_PART_APOLLO5B) || \
    defined(AM_PART_APOLLO510L) || defined(AM_PART_APOLLO330P) || \
    defined(AM_PART_ATOMIQ110)
    return am_hal_cachectrl_dcache_invalidate(NULL, true);
#elif defined(AM_PART_APOLLO4P) || defined(AM_PART_APOLLO4L) || defined(AM_PART_APOLLO4)
    return am_hal_daxi_control(AM_HAL_DAXI_CONTROL_INVALIDATE, NULL);
#else
    return NSX_CACHE_UNSUPPORTED;
#endif
}

uint32_t nsx_cache_sync_shared_data(void)
{
    /* Conservative bidirectional sync point for a shared buffer. */
#if defined(AM_PART_APOLLO510) || defined(AM_PART_APOLLO510B) || \
    defined(AM_PART_APOLLO5A) || defined(AM_PART_APOLLO5B) || \
    defined(AM_PART_APOLLO510L) || defined(AM_PART_APOLLO330P) || \
    defined(AM_PART_ATOMIQ110)
    /* Clean + invalidate: publish writes and drop stale lines in one step. */
    return am_hal_cachectrl_dcache_invalidate(NULL, true);
#elif defined(AM_PART_APOLLO4P) || defined(AM_PART_APOLLO4L) || defined(AM_PART_APOLLO4)
    /* DAXI flush already performs flush + invalidate of the write buffer. */
    return am_hal_sysctrl_bus_write_flush();
#else
    return NSX_CACHE_UNSUPPORTED;
#endif
}

/*
 * Guard against capability/implementation drift. The NSX_CACHE_HAS_* macros in
 * nsx_mem.h are the public contract; each must agree with the branch the
 * matching function above actually compiles. The locals below re-derive the
 * implemented behavior from the same AM_PART ladders used in those functions,
 * so if the two ever diverge the build fails here rather than silently
 * advertising a guarantee that is not implemented.
 */
#if defined(AM_PART_APOLLO510) || defined(AM_PART_APOLLO510B) || \
    defined(AM_PART_APOLLO5A) || defined(AM_PART_APOLLO5B) || \
    defined(AM_PART_APOLLO510L) || defined(AM_PART_APOLLO330P) || \
    defined(AM_PART_ATOMIQ110)
  #define NSX_CACHE_IMPL_PUBLISH_     1
  #define NSX_CACHE_IMPL_INVALIDATE_  1
  #define NSX_CACHE_IMPL_SYNC_        1
#elif defined(AM_PART_APOLLO4P) || defined(AM_PART_APOLLO4L) || defined(AM_PART_APOLLO4)
  #define NSX_CACHE_IMPL_PUBLISH_     1
  #define NSX_CACHE_IMPL_INVALIDATE_  1
  #define NSX_CACHE_IMPL_SYNC_        1
#elif defined(AM_PART_APOLLO3) || defined(AM_PART_APOLLO3P)
  #define NSX_CACHE_IMPL_PUBLISH_     1
  #define NSX_CACHE_IMPL_INVALIDATE_  0
  #define NSX_CACHE_IMPL_SYNC_        0
#else
  #define NSX_CACHE_IMPL_PUBLISH_     0
  #define NSX_CACHE_IMPL_INVALIDATE_  0
  #define NSX_CACHE_IMPL_SYNC_        0
#endif

_Static_assert(NSX_CACHE_HAS_PUBLISH_WRITES == NSX_CACHE_IMPL_PUBLISH_,
               "NSX_CACHE_HAS_PUBLISH_WRITES disagrees with nsx_cache_publish_writes()");
_Static_assert(NSX_CACHE_HAS_INVALIDATE_OBSERVED == NSX_CACHE_IMPL_INVALIDATE_,
               "NSX_CACHE_HAS_INVALIDATE_OBSERVED disagrees with nsx_cache_invalidate_observed_data()");
_Static_assert(NSX_CACHE_HAS_SYNC_SHARED == NSX_CACHE_IMPL_SYNC_,
               "NSX_CACHE_HAS_SYNC_SHARED disagrees with nsx_cache_sync_shared_data()");
