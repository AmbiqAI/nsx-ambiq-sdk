/* Coherence helpers in nsx_cache.c against a recording HAL: which operation each
 * helper issues, that HAL status reaches the caller, and that the capability
 * macros match what the test expects for the family. */
#include <assert.h>
#include <stddef.h>

#include "am_mcu_apollo.h"
#include "nsx_mem.h"

_Static_assert(NSX_CACHE_HAS_PUBLISH_WRITES == EXPECT_PUBLISH, "publish capability");
_Static_assert(NSX_CACHE_HAS_INVALIDATE_OBSERVED == EXPECT_INVALIDATE, "invalidate capability");
_Static_assert(NSX_CACHE_HAS_SYNC_SHARED == EXPECT_SYNC, "sync capability");

enum { NONE = -1, DAXI_INVALIDATE, DAXI_FLUSH, DCACHE_INVALIDATE, DCACHE_CLEAN_INVALIDATE, DCACHE_CLEAN, AP3_FLUSH };

static int calls, last_op = NONE;
static const void *last_arg;
static uint32_t hal_status;

static uint32_t record(int op, const void *arg) {
    calls++;
    last_op = op;
    last_arg = arg;
    return hal_status;
}

struct am_hal_cachectrl_config_t { int unused; };
const am_hal_cachectrl_config_t am_hal_cachectrl_defaults;
uint32_t am_hal_cachectrl_config(const am_hal_cachectrl_config_t *cfg) { (void)cfg; return 0; }
uint32_t am_hal_cachectrl_enable(void) { return 0; }
uint32_t am_hal_cachectrl_disable(void) { return 0; }

#if defined(AM_PART_APOLLO4P) || defined(AM_PART_APOLLO4L)
uint32_t am_hal_daxi_control(am_hal_daxi_control_e eControl, void *pArgs) {
    assert(eControl == AM_HAL_DAXI_CONTROL_INVALIDATE || eControl == AM_HAL_DAXI_CONTROL_FLUSH);
    return record(eControl == AM_HAL_DAXI_CONTROL_INVALIDATE ? DAXI_INVALIDATE : DAXI_FLUSH, pArgs);
}
#elif defined(AM_PART_APOLLO3P)
uint32_t am_hal_sysctrl_bus_write_flush(void) { return record(AP3_FLUSH, NULL); }
#elif defined(AM_PART_APOLLO510)
uint32_t am_hal_cachectrl_icache_enable(void) { return 0; }
uint32_t am_hal_cachectrl_icache_disable(void) { return 0; }
uint32_t am_hal_cachectrl_dcache_enable(bool bClean) { (void)bClean; return 0; }
uint32_t am_hal_cachectrl_dcache_disable(void) { return 0; }
uint32_t am_hal_cachectrl_dcache_invalidate(am_hal_cachectrl_range_t *pRange, bool bClean) {
    return record(bClean ? DCACHE_CLEAN_INVALIDATE : DCACHE_INVALIDATE, pRange);
}
uint32_t am_hal_cachectrl_dcache_clean(am_hal_cachectrl_range_t *pRange) { return record(DCACHE_CLEAN, pRange); }
#endif

/* Call one helper with the HAL returning `status`; check the single HAL call it
 * made (or that it made none and reported the guarantee as unsupported). */
static void check(uint32_t (*helper)(void), int expected_op, uint32_t status) {
    calls = 0;
    last_op = NONE;
    last_arg = &calls;
    hal_status = status;
    const uint32_t result = helper();
    if (expected_op == NONE) {
        assert(calls == 0 && result == NSX_CACHE_UNSUPPORTED);
        return;
    }
    assert(calls == 1 && last_op == expected_op && last_arg == NULL);
    /* AP3's bus-flush read carries no status, so success is reported. */
    assert(result == (expected_op == AP3_FLUSH ? 0 : status));
}

int main(void) {
    for (uint32_t status = 0; status <= 7; status += 7) {
        check(nsx_cache_publish_writes, EXPECT_PUBLISH_OP, status);
        check(nsx_cache_invalidate_observed_data, EXPECT_INVALIDATE_OP, status);
        check(nsx_cache_sync_shared_data, EXPECT_SYNC_OP, status);
    }
    return 0;
}
