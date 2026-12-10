"""Coherence helpers in nsx_cache.c: HAL operation, status propagation and capability flags per family."""
import os
import re
import shutil
import subprocess

import pytest

# family: (publish, invalidate, sync) HAL operation, or NONE where the guarantee is unsupported.
FAMILIES = {
    'apollo3p': ('AP3_FLUSH', 'NONE', 'NONE'),
    'apollo4p': ('DAXI_FLUSH', 'DAXI_INVALIDATE', 'DAXI_FLUSH'),
    'apollo4l': ('DAXI_FLUSH', 'DAXI_INVALIDATE', 'DAXI_FLUSH'),
    # A plain whole-cache invalidate would discard every dirty line in the D-cache, so invalidate also cleans.
    'apollo510': ('DCACHE_CLEAN', 'DCACHE_CLEAN_INVALIDATE', 'DCACHE_CLEAN_INVALIDATE'),
}


@pytest.mark.parametrize('family', FAMILIES)
def test_cache_coherence_helpers(repo_root, tmp_path, family):
    compiler = shutil.which('cc')
    assert compiler, 'Host C compiler required for cache coherence tests'
    fixture = repo_root / 'tests/fixtures/cache-coherence'
    core = repo_root / 'modules/nsx-core'
    ops = FAMILIES[family]
    defines = [f'-DEXPECT_{name}_OP={op}' for name, op in zip(('PUBLISH', 'INVALIDATE', 'SYNC'), ops)]
    defines += [f'-DEXPECT_{name}={int(op != "NONE")}' for name, op in zip(('PUBLISH', 'INVALIDATE', 'SYNC'), ops)]
    binary = tmp_path / 'cache'
    environment = os.environ.copy()
    environment.pop('GCC_ROOT', None)
    subprocess.run([compiler, '-std=c11', '-Wall', '-Wextra', '-Werror', '-DAM_PART_' + family.upper(),
                    *defines, '-I' + str(fixture), '-I' + str(core / 'includes-api'),
                    str(fixture / 'main.c'), str(core / 'src/nsx_cache.c'), '-o', str(binary)],
                   check=True, capture_output=True, text=True, env=environment)
    subprocess.run([str(binary)], check=True, capture_output=True, text=True, timeout=5)


def _declaration(text, pattern):
    match = re.search(pattern, text, re.S)
    assert match, pattern
    return re.sub(r'\s+', ' ', match.group(0))


@pytest.mark.parametrize('part', ('apollo4p', 'apollo4l'))
def test_cache_fixture_matches_apollo4_hal(repo_root, part):
    # The fixture's DAXI enum and flush macro must be the SDK's, or the opcode checks prove nothing.
    hal = repo_root / f'modules/nsx-ambiqsuite/sdk/mcu/{part}/hal'
    mock = (repo_root / 'tests/fixtures/cache-coherence/am_mcu_apollo.h').read_text()
    enum = r'typedef enum\s*\{\s*AM_HAL_DAXI_CONTROL_INVALIDATE.*?\}\s*am_hal_daxi_control_e;'
    flush = r'#define am_hal_sysctrl_bus_write_flush\(\)\s*\\\s*\n\s*am_hal_daxi_control\([^)]*\)'
    assert _declaration(mock, enum) == _declaration((hal / 'mcu/am_hal_cachectrl.h').read_text(), enum)
    assert _declaration(mock, flush) == _declaration((hal / 'am_hal_sysctrl.h').read_text(), flush)
