# Changelog

## Unreleased

- Apollo4: NSX startup (`nsx_system_init()`, `nsx_hw_init()`,
  `nsx_minimal_hw_init()`) and `nsx_power_configure()` set the DAXI to 32
  buffers with unused shared lines aged out after 1024 to 3072 cycles. Startup
  previously kept either 4 buffers, which slows loops that read more than 4
  SSRAM regions at once, or the AmbiqSuite default, which ages lines out
  within a few cycles and so slows every SSRAM data read.
  `nsx_power_configure()` previously disabled ageing.
- Apollo4: `nsx_cache_invalidate_observed_data()` invalidates the DAXI line
  buffers, which hold read data for SSRAM, extended SRAM and MSPI apertures,
  and `NSX_CACHE_HAS_INVALIDATE_OBSERVED` is 1. It previously reported
  unsupported on the grounds that Apollo4 does not cache data reads.
- Docs: `nsx_mem.h` and the nsx-core README give the Apollo4 order for DMA
  buffers: `nsx_cache_publish_writes()` before a transfer (including a
  receive into a buffer the CPU wrote earlier, since DAXI invalidate leaves
  buffered CPU writes in place), a 16-byte-aligned, line-padded receive buffer
  with no CPU writes during the transfer, and
  `nsx_cache_invalidate_observed_data()` after a receive. On Apollo5-class
  parts the same steps apply with a 32-byte-aligned, line-padded buffer.
- Apollo5-class parts: `nsx_cache_invalidate_observed_data()` cleans and
  invalidates the whole D-cache, the same operation as
  `nsx_cache_sync_shared_data()`. Through 5.2.33 it invalidated without
  cleaning, which discarded every dirty line in the D-cache (stack, globals,
  other buffers), not only stale copies of the DMA buffer. Code that wrote a
  receive buffer and relied on that discard must now call
  `nsx_cache_publish_writes()` before starting the transfer; otherwise the
  clean writes the CPU's data back over the received data.

## 5.2.33 - 2026-11-22

- Reconfiguring a build directory with a different SDK root now selects the
  matching HAL and BSP archives. Explicit archive selections stay pinned.
  For an ambiguous legacy cache entry, CMake prints how to clear it with
  `-U` or explicitly pin the archive with `-D`.
- Retain the AmbiqSuite payload and all 73 archives from 5.2.32. Update the
  BLE Device Information default firmware revision to 5.2.33.

## 5.2.32 - 2026-11-21

- Read live power-domain status through `nsx_power_status_read()`. A validity
  mask identifies which status words each target supplies (#244).
- Count raw buck regulator pulses with caller-owned timers on supported Apollo
  targets, including linked CTIMER pairs on Apollo3. Apollo330 Plus and
  Apollo510 Lite return unsupported for pulse counting (#240, #241, #243).
- Add path-scoped license declarations to SDK and board manifests (#238, #242).
- Adopt the upstream Cordio notices for 42 files and remove the unused FreeRTOS
  port source `wsf_math.c` and header `wsf_intrinsic.h` (#73).
- Carry forward the v5.2.31 AmbiqSuite provider and all 73 prebuilt archives.
  Update the BLE Device Information default firmware revision to 5.2.32.

## 5.2.31 - 2026-11-20

- Add asynchronous PSRAM reads into DTCM with per-client completion on AP510
  and AP510B. Preserve blocking DMA buffer ownership after timeouts and improve
  burst sizing on AP510 (#207, #209, #211, #215).
- Add an opt-in BSP v2 contract and board-neutral provider dependencies.
  Registry-managed apps require neuralspotx 0.9.6 or newer, including on built-in EVBs.
- Correct experimental AT110 startup, shutdown reporting and NPU timer handling.
- Validate staged SDK snapshots and add revision-bound local and farm checks.
- Retain the 5.2.30 AmbiqSuite payload and all 73 archives. Update the BLE Device
  Information firmware revision to 5.2.31.

## 5.2.30

- Remove the invalid weak vendor `_sbrk` stub from the rebuilt HAL archives;
  retain NSX's bounded allocator and force-link protection (#42, #199, #201).
- Preserve the reviewed provider headers, driver fixes and XSPI corrections.
- Add pre-main C++ allocation link controls and a shipped-archive symbol check.
- Verify GCC startup/runtime on AP330, AP510B and AP4 KXR (21 cases).


All notable distribution changes are recorded here.

## 5.2.29 - Unreleased

- Refresh the AmbiqSuite provider to pinned `stable-2026.11.05` content and
  rebuild all 73 HAL/BSP archives from a recorded prepared source.
- Bind intake to exact source revisions and reviewed source patches; reserve
  sufficient aligned AT110 XSPI caller storage across supported compiler ABIs.
- Preserve C++ compatibility and update the EM9305 RX transport, deferred
  retries, queued TX storage and full-duplex RX scratch capacity.
- Verify GCC integration against 5.2.28 on AP3 Blue Plus, AP4 Blue Plus KXR,
  AP330 Plus, AP510 and AP510B, plus AP510 USB and AP510B BLE traffic.
  Exact evidence and exclusions are in `release/qualification-5.2.29.md`.
- Update BLE Device Information Service default firmware version to 5.2.29.

## 5.2.28 - 2026-11-04

- Make `AM_SHARED_RW` safe in either NSX/HAL header order and preserve shared
  SRAM placement through explicit HAL compiler selectors and the canonical
  Atomiq part selector (#187).
- Stop asynchronous BLE notification timers and stop synchronous notification
  timers after disconnect, preserving restored subscriptions (#184, #186).
- Reject unsupported AT110 timer integration explicitly (#182).
- Add required startup-seam qualification profiles and bounded standalone UART
  startup observation (#176, #178). These are test capabilities, not new
  hardware qualification claims.
- Keep the generated AmbiqSuite payload (`modules/nsx-ambiqsuite/sdk/`) and
  all 73 HAL/BSP archives unchanged; update wrapper version metadata.

## 5.2.27 - 2026-10-28

- Fix C++ constructor startup on Apollo2/3/3 Plus, small-M55 memory bounds,
  shared startup copy ranges, ArmClang load bounds and vendor ABI selection.
- Keep `SystemCoreClock` synchronized with supported performance changes.
- Correct PDM buffer sizing, error handling, continuous DMA, sample packing,
  cache ownership and decimation. Guard incompatible CPU/audio clock changes.
- Validate startup requests before hardware effects, share one-attempt startup
  ownership, propagate setup errors and coordinate debug output lifecycle.
- Reject unproven AP4 memory reductions, honor USB preservation, repair TempCo
  cleanup/capture, and adapt AP510L power setup to its HAL capabilities.
- Fix AP3 normal/burst selection, share verified family performance selection,
  and correct timer-period conversion.
- Fix nested USB callback ownership, bounded CDC transfers and connection-state
  snapshots; add combined I2C transfers with repeated-start/STOP semantics.
- Add revision-bound SDK inventory/patch reviews and fixed-harness comparisons.
- Add local pytest/Unity hardware qualification, explicit board/probe profiles,
  startup/runtime checks and verified per-session J-Link device packs.
- Validate seven core cases on AP3 Blue Plus, AP4 Blue Plus KXR, AP330 Plus,
  AP510 and AP510B, plus selected startup/performance/debug/timer/policy tests.
  Release-candidate generated-app acceptance and limitations are recorded in
  `release/qualification-5.2.27.md`.
- Keep all 73 HAL/BSP archives and the entire provider payload unchanged from
  v5.2.26. This is an NSX integration release, not a new AmbiqSuite intake.
- AP3 microphone capture and adjusted-HFRC2 audio qualification remain open;
  core tests do not qualify peripherals or standalone cold boot. See
  `release/qualification-5.2.27.md` for evidence and exclusions.

## 5.2.26 - 2026-10-18

- C++ translation units that include the AmbiqSuite HAL now build with ATfE
  (clang++); they failed with `#error Compiler is unknown` and related errors
  (issue #81, PR #83). Intake patches
  `sdk-intake/patches/stable/001-clang-cxx-compiler-detection.patch` and
  `002-clang-cxx-unnamed-bitfield-qualifiers.patch` change 26 provider
  files, 40 lines: 23 headers and 3 `devices/am_devices_mspi_psram_*.c`
  sources, which no NSX module compiles. C builds, gcc builds and armclang builds select the same
  code as before, and register struct layout is unchanged. Recorded as the
  `clang-cxx-header-compat` ownership exception and known deviation; the
  upstream AmbiqSuite fix is tracked in issue #82.
- `nsx-psram` lists `apollo510dL_evb` and `apollo510L` as compatible (issue
  #76, PR #77). The driver must still be chosen explicitly with
  `NSX_PSRAM_USE_BA_DRIVER`; the rev 2 EVB has no PSRAM fitted.
- CI workflows declare read-only token permissions (PR #80).
- The apollo2, apollo3 and apollo3p GCC linker scripts in `nsx-core` define
  `__HeapBase` / `__HeapLimit`, which the force-linked `_sbrk` needs (issue
  #85, PR #86). Apollo3/Apollo3P GCC and ATfE apps link for the first time;
  they failed already on `v5.2.24`. Verified with `ble_webble` on the Apollo3
  Blue Plus EVB (gcc and ATfE). apollo2 still does not build, for an unrelated
  reason. Known open issue (#87): C++ global constructors do not run on
  apollo2/apollo3/apollo3p. Their `startup_gcc.c` never calls
  `__libc_init_array`, and their linker scripts define no `.init_array`
  section or bounds.
- Bumps the BLE DIS default firmware revision to `5.2.26`.
- No archive changes: every HAL/BSP archive and the artifact manifest are
  byte-identical to `v5.2.25`. All 67 non-atomiq110 archives are
  byte-identical to `v5.2.24`.
- `v5.2.25` was tagged but its GitHub release was not published, so boards
  moving from `5.2.24` also receive the 5.2.25 content below for the first
  time. `release/nsx-ambiq-sdk-5.2.26.yaml` (`consumer_upgrade`) lists the
  changes per starting version.
- Corrects the `nsx-cordio` vendored-revision label. 5.2.25 recorded it as
  `stable-2026.09.01 (3062036c4f)`, but the cordio/uECC sources were never
  re-vendored; they are the `stable-2026.06.18` (`caaf5af860`) tree plus NSX
  edits. The label now says so, and `NSX_VENDORED_VERSION.txt` and the module
  README list the NSX edits. No cordio/uECC source change.
- Records the provider payload's real provenance, unchanged since 5.2.25.
  Apollo headers and archives are `stable-2026.06.18` (`caaf5af8`) content.
  The experimental atomiq110 headers are the `npu-drop-2026.07.09` payload.
  The atomiq110 atfe/acfe archives are recorded as built from `3062036c4f`,
  and its gcc archives come from an unrecorded, older source. The release
  title and the per-train `archive_sets` say the same. The atomiq110 headers
  and archives do not fully match; this is recorded as the open known
  deviation `atomiq110-header-archive-mismatch`.
- CI checks out full git history, so the record's archive and upgrade-path
  checks run there, and they fail rather than skip when history is missing
  under `CI=true`.

## 5.2.25 - 2026-09-04 (tagged, not published)

- Carries the atomiq110 platform work merged after the immutable `v5.2.24`
  tag (PR #46): atomiq110 HAL/BSP artifacts, `nsx-power`/`nsx-core` atomiq110
  backends, and the new `nsx-npu` module (Ethos-U85 glue), plus atomiq110
  STIMER timebase unit tests and an on-FPGA hardware test.
- Re-pins the AmbiqSuite provider snapshot to `stable-2026.09.01`, source
  commit `3062036c4f3e7822d27e6a842f226f423328a25a` (includes the RTL drop 10
  register sync).
- Rebuilds the atomiq110 HAL/BSP archives for all three toolchain trains
  (gcc, atfe/ATfE 22.1.0, acfe/ACfE 6.24 with verified
  `-fshort-wchar -fshort-enums` ABI) from that snapshot. All non-atomiq110
  archives are carried over byte-unchanged from the `5.2.23`/`5.2.24`
  payload.
- Records the atomiq110 INTERNAL-marker sanitation (deletion-only,
  tool-reproducible, no artifact hash changes; issue #52) and the
  `nsx-ethos-u-driver` external-module scope boundary as known deviations.
- `nsx-ethos-u-driver` is not part of this distribution; it is resolved from
  `AmbiqAI/nsx-ethos-u-driver` (pinned at `nsx-ethos-u-driver-v0.1.2`)
  by the neuralspotx registry at workspace-assembly time.

## 5.2.24 - 2026-08-03

- Corrects the promoted artifact manifest, which recorded superseded `sha256`
  values for 22 of the 23 `acfe` (armclang) HAL/BSP archives shipped in
  `5.2.23`. The archives themselves were always correct; only their recorded
  provenance was stale.
- **No promoted archive bytes change.** The binary payload of `5.2.24` is
  identical to `5.2.23`, still built from AmbiqSuite snapshot
  `stable-2026.06.18`, source ref `stable`, source commit
  `caaf5af86087881647f56c70646c748d40c86e23`.
- Records `acfe` ABI provenance (`-fshort-wchar -fshort-enums`) in the artifact
  manifest, and emits ABI-affecting flags from
  `sdk-intake/build_ambiqsuite.py` so future intakes keep recording them.
- Hardens the promotion path so the drift cannot recur:
  `promote_provider_payload` now verifies that the manifest it promotes
  describes the archives it promoted, and `--promote-only` fails closed instead
  of synthesizing a manifest for archives it did not build.
- Adds `tests/test_artifact_baseline.py`, which verifies the real committed
  payload against the real committed manifest in CI, pins the published archive
  inventory, and rejects symlinked or undeclared archives. This is the check
  that was missing when the drift was introduced; it fails on the `5.2.23` tree.
- Bumps the BLE Device Information Service default firmware revision to
  `5.2.24` and pins it to the distribution version in tests; it had silently
  stayed at the previous version through a release.
- Documents the full investigation, per-artifact hashes, root-cause commit,
  ownership, and impact in `docs/acfe-artifact-manifest-forensics.md`.
- `5.2.23` remains published and immutable. Its tag, release, and commit
  `2eba24ad776096784764cbe91c8176b434dd3bdf` are unchanged; this correction is
  published as a new distribution version per `docs/versioning.md`.

## 5.2.23 - 2026-07-28

- Establishes the first immutable tagged golden baseline for `nsx-ambiq-sdk`.
- Pins the promoted provider payload to AmbiqSuite snapshot
  `stable-2026.06.18`, source ref `stable`, source commit
  `caaf5af86087881647f56c70646c748d40c86e23`. Repository evidence does not
  identify this snapshot as an official numbered AmbiqSuite release.
- Includes the qualified NSX adapter scope for staged Apollo2, Apollo3,
  Apollo4, Apollo330, and Apollo510 SoCs and boards, including the coherent
  `nsx-psram` 1.0 API.
- Aligns every manifest under `modules/` to distribution version `5.2.23`
  while preserving independent public API versions such as
  `NSX_PSRAM_V1_0_0`.
- Excludes descriptor-only `apollo5b` / `apollo5b_evb` and experimental
  `atomiq110` / `atomiq110_fpga_turbo` from the qualified release scope.
- Records software, descriptor, artifact, representative link-smoke, and
  limited feature-level hardware evidence in
  `release/qualification-5.2.23.md`; no release-wide hardware qualification
  is claimed.
