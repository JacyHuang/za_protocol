# Integration validation - 2026-11-23

Authority: /home/share/temp/luban-lite, target
d21x_demo100-nor_rt-thread_lihang_meter_defconfig.

## Passed software checks

- Baseline:8 existing targeted CTests passed before extraction.
- Independent component:4/4 CTests passed with ASan/UBSan, including15 codec
  groups, state/event contracts, C++ header/C linkage and SDK-mocked
  Luban UART-only port tests. Baremetal and Luban-Lite caller-owned-loop examples compile.
- Product:55/55 PC CTests passed after the UART-only migration (54 existing plus
  the actual project RX runtime test). The existing
  33-key width fixtures were extended; protocol/UI/retained values/temperature/
  cruise/trip reset/buttons/sound/projection/upgrade and UART scheduling checks
  remain active. UI mapping/render code was not changed.
- D21 source compilation passed through the project's normal m workflow.
  The initial protocol CRC collision and iterator warnings were fixed;
  the last build has no protocol compile error or new protocol warning.

Commands executed:

```sh
cmake -S components/za_protocol -B components/za_protocol/build -DZA_SANITIZERS=ON
cmake --build components/za_protocol/build -j4
(cd components/za_protocol/build && ctest --output-on-failure)
cmake -S packages/artinchip/lvgl-ui/aic_demo/lihang_meter/pc -B packages/artinchip/lvgl-ui/aic_demo/lihang_meter/pc/build
cmake --build packages/artinchip/lvgl-ui/aic_demo/lihang_meter/pc/build -j4
(cd packages/artinchip/lvgl-ui/aic_demo/lihang_meter/pc/build && ctest --output-on-failure -j4)
bash -ic 'source tools/onestep.sh && lunch d21x_demo100-nor_rt-thread_lihang_meter_defconfig && eval m'
```

## Full firmware build and dependency integration: PASS

The standard m workflow completed successfully again on 2026-11-23 after the
UART-only migration and public API classification. The original full integration passed on 2026-11-17. The earlier
missing zalink_auto_video_info_get dependency is resolved by the matching
ZALink V2.0.0 header/archive from /home/share/temp/zalink_hicar. Its platform
audio/AEC APIs use the paired ZABlue V2.6.3 header/archive built from
/home/share/projects/btstack. Product audio remains disabled as before.

Per the user's final choice, this SDK installs ZALink with
ZALINK_WITH_HICAR=OFF: CarPlay and Android Auto are included; HiCar SDK/entry
objects are excluded. Both ON and OFF library builds passed. OFF archive
symbol checks and the final ELF confirm CarPlay/Auto/video getter presence
and no HiCar backend dependency. The upstream build option defaults to ON.

Build the installed ZALink configuration with:

    cd /home/share/temp/zalink_hicar
    ZALINK_WITH_HICAR=OFF LUBAN_SDK=/home/share/temp/luban-lite ./luban_d21.sh

SDK tools/onestep.sh retains these two explicitly integrated archives when their
adjacent *-source.txt markers exist, instead of checking out the old SDK binaries.
The markers record source, build command, version and archive SHA-256.
Always update each header/archive pair together.

OS FIT: 9,238,528 bytes (about 8.81 MiB), within the unchanged 9,437,184-byte
OS partition; 198,656 bytes remain. No partition/compression changes were made.
Default firmware: 15,246,848 bytes, SHA-256
0ba91b9b2a0743f5413b86e85e2baf3c51c5537901987b7adc6994b5993ef2b4.

Original firmware output:

    /home/share/temp/luban-lite/output/d21x_demo100-nor_rt-thread_lihang_meter/images/d21x_demo100_nor_v1.0.0.img

Log in the default Ubuntu output:

    output/d21x_demo100-nor_rt-thread_lihang_meter/protocol-extraction-build.log

All 55 PC CTests passed; d21_usb_package_validation was repeated and passed
against the newly generated 2026-11-23 default image. No firmware/ELF/MAP/BIN/static-library
delivery copy has been created; normal downstream header/archive installation
was required for integration. Actual UART/DMA, display, CarPlay/Auto connection
and upgrade behavior still require board verification.

## Source management

2026-11-23 follow-up: the Windows host now uses this component at
D:/project/za/za_protocol_tools/shared/za_protocol through the optional .NET
binding. The old portable source entry forwards to it; C# CRC/framing/TLV/
stream algorithms were removed. The host's UI, serial and file/upgrade business
remain outside this component.

Additional checks passed:

- MSVC x86/x64: 15 codec groups, service contracts, C++ and baremetal compilation.
- Real .NET x86/x64 processes: ABI, codec, split stream and GC lifetime.
- Default Windows build and 75 host self-tests, all existing UI smoke flows,
  plus an embedded-library x86 runtime test. Default EXE remains
  D:/project/za/za_protocol_tools/dist/ZAProtocolTester.exe (V1.11).
- Strict C99 freestanding RV32IMAC/ILP32 and RV64IMAC/LP64 syntax checks.
- CMake with ZA_DOTNET_BINDING=ON and ZA_SANITIZERS=ON, including the native
  shared bridge, plus 4/4 independent CTests.
- SHA-256 equality of all 35 shared source/document/build files between the
  Windows and Ubuntu component directories.

The initial desktop-only step did not require a new D21 build. The subsequent
UART-only migration did run the complete D21 m workflow, as recorded above.
Hardware and other chip/compiler combinations are not claimed as tested.

The component and product directories were already untracked in the SDK before
this task. Existing unrelated modifications are retained. The protocol checkout is
associated with https://github.com/JacyHuang/za_protocol.git. Its initial publication
is authorized by the user. Luban-Lite records components/za_protocol as a submodule;
the Windows host directory is not yet a Git parent repository, so its shared checkout
remains independent. No unrelated SDK files are staged.

## UART-only migration - 2026-11-23

- Removed the component's combined RT-Thread layer and its worker/locking API.
- Added include/za_proto_port.h and port/luban_lite/za_proto_port.c: UART init/deinit,
  read/write, RX notification and UART RX mode query only. The implementation
  creates no thread, semaphore, mutex or clock and never calls feed/tick.
- The actual lihang_meter za_dashboard_rtt.c owns RX priority12, stack4096,
  time slice10,20ms periodic wake, state/TX locks, monotonic time and100ms timeout.
- UART3,115200/8N1,FIFO2048,DMA/INT selection,BSP configuration, quiet logs,
  complete-frame button/trip handling and unified upgrade TX are preserved.
- Core and selected UART port SConscript files are included separately.
- Independent 4/4 CTests and MSVC x86/x64 pass, including the UART-only mock
  that provides no thread/mutex/semaphore APIs. The public UART header compiles
  from C++ and the Luban integration example uses a caller-owned main loop.
- Product 55/55 CTests pass. The new test compiles the actual product RX source
  and checks failed initialization rollback, notification-to-worker handoff,
  unlocked snapshot callbacks, same-frame trip actions, duplicate events,
  residual-frame timeout, concurrent short TX and release/reopen.
- Windows default build,75 self-tests,existing UI flows and embedded-library
  x86 runtime checks pass; C# continues using the same unchanged codec/service.
- The new D21 ELF contains za_proto_port_* and no former combined-runtime symbols.
  Firmware remains at its original Ubuntu output; no delivery copies were made.
- Current shared source set has35 files; Windows/Ubuntu parity is checked by SHA-256.
  Melis remains unimplemented. No hardware serial/display/upgrade test is claimed.

## API classification and document conversion - 2026-11-23

- All public C symbols and constants use za_proto_* / ZA_PROTO_*; headers are
  za_proto_codec.h, za_proto_service.h and za_proto_port.h. The C/.NET bridge
  exports za_proto_dotnet_* and validates ABI 2. Wire bytes remain unchanged.
- The actual za_common.h from /home/share/projects/btstack/za_prj/za_common
  compiles with all three public headers in both inclusion orders. The existing
  za_common source is unchanged; its older protocol format is not interchangeable.
- PROTOCOL.md preserves all nonblank source paragraphs and table cells from the
  DOCX, checked after whitespace/Markdown normalization (433 items). The merged
  wire-layout table was explicitly restructured; all 33 vehicle KEYs are retained.
  All 13 Markdown tables have consistent column counts.
- New namespace: 4/4 independent ASan/UBSan CTests and 55/55 product CTests pass.
  The standard D21 m build passes; package validation passes against its new image.
- MSVC x86/x64 core/service/C++/UART mocks and real .NET processes pass. The host's
  legacy portable C/C++ tests (15 groups), default build, 75 self-tests, UI flows
  and embedded x86 runtime pass after updating the bindings and compatibility shim.
- Existing za_dashboard_* UI entry points, CarPlay/Auto configuration and product
  behavior are preserved. Hardware UART, display and projection are not tested.

## Protocol update - 2026-12-03

Authority for this protocol/host update: D:/project/za/za_protocol_tools.
Current DOCX SHA-256:
e2a620bb78e3d5cae86dd29ef800a76d3bab38767bc1b13a2ac3cdee49a31187.

- Vehicle KEY22: 9-byte charging state/mV/mA, independently unavailable measurements,
  zero values, reserved state preservation and received lengths0..255.
- CMD04/KEY01: raw32-bit lux, command isolation, duplicate/unknown keys and malformed
  TLV transaction rejection. Service snapshots cover valid zero, invalid widths,
  change metadata, independent instances and uint32 clock wrap.
- MSVC x64 and x86: 16 codec groups, state/event contracts, C++ linkage, baremetal
  examples and UART-only Luban mocks pass.
- Actual .NET x64/x86 binding processes pass; the default host build,80 self-tests,
  all UI smoke flows and embedded-native x86 runtime pass.
- Host UI tests cover charging input and missing values, lux single/combined TX/RX,
  all existing simulations including the two-wheeler flow, buttons and MCU upgrade.
- Legacy portable x64 C/C++15-group regression passes.
- Documentation is regenerated from the latest DOCX; source hash and all original
  paragraphs/table cells are retained, except the explicitly restructured merged
  frame-layout table.
- No firmware or board test is part of this update. Earlier D21 build evidence above
  belongs to the earlier pinned library version, not this new protocol revision.

## Protocol update - 2026-12-04

Authority: D:/project/za/za_protocol_tools; corrected DOCX SHA-256:
477bb3504eeef9aae5a1b7d7de12aa72c4827d6589048f51e707fd72e85bf760.

- CMD05 KEY01/02/03 widths4/4/1, uint32 count, zero interval, direction-aware
  descriptions, duplicate/unknown keys, malformed-frame transaction rejection
  and every received KEY width0..255 pass.
- Master snapshots retain partial fields with validity, revision, per-field age
  and uint32 time wrap. Repeated startup notices reach the project observer;
  no UART, timer or automatic TX was added to the portable core.
- Vehicle KEY23 covers day/night/reserved raw values, exact-width validity and
  bit34 of the presence mask. The complete35-key frame is176bytes.
- MSVC x64/x86:17 codec groups, state/event contracts, C++ linkage, baremetal
  examples and UART-only Luban mocks pass. .NET x64/x86 process tests pass.
- Default host build,87 self-tests, all UI flows and embedded-native x86 runtime pass.
  New flows cover deferred startup reports, ordered frameIDs, optional CANBox
  metadata, repeated notices, disabling auto-report, count wrap and periodic TX.
- Project heartbeat tests cover the1000ms default, interval changes, zero disable,
  resume, skipped late slots, send failure and session reset.
- Existing two-wheeler, charging/lux, simulation, buttons and MCU upgrade flows pass.
  Legacy portable x64 C/C++15-group regression passes.
- At50ms default full-state cadence, AES/PKCS7 frames now occupy69800bit/s of
  the115200 8N1 link (about61%); timing/cadence remains unchanged.
- Markdown is checked against the corrected DOCX. No board/firmware test or D21
  submodule update is claimed for this host/library revision.

## Sub-MCU version update - 2026-12-04

DOCX SHA-256:06e9b6a007c6d70bf0158b4cc3ac560aea18c88062dee52c86f1ba7c64abc312.

- CANBox KEY05 uses1-byte ID01..FF plus0..254 raw version bytes; no NUL terminator
  or character encoding is inferred. Independent fixed frame and all IDs/widths pass.
- Optional per-ID cache tests cover multiple IDs in one frame, last same-ID report,
  raw NUL/non-ASCII data,254-byte storage/copy, empty versions, parent version isolation,
  full-cache drops, known-ID refresh, uint32 age wrap and locked getters from on_frame.
- Disabled cache, invalid ID0, missing ID, bad pointer/capacity and malformed whole-frame
  rejection pass. No fixed255-entry table, heap allocation or new OS API is used.
- MSVC x64/x86:18 codec groups, state/event contracts, C++ linkage, baremetal examples
  and UART-only Luban mocks pass. Real .NET x64/x86 process tests pass.
- Default host build,90 self-tests, UI smoke flows and embedded x86 runtime pass.
  UI tests cover multiple configured sub-MCUs, individual254-byte maxima and automatic
  CMD03 reporting after CMD05 startup notifications. Existing upgrade/heartbeat flows pass.
- Legacy portable x64 C/C++15-group regression passes.
- Protocol Markdown and snapshots are updated from the new DOCX. No D21 firmware,
  submodule revision change or physical UART test is claimed for this update.

## 2026-12-07 - CMD05 extensions (0.6.0)

- Authority: latest host DOCX SHA256
  52532ee132f54539920850a319935286c93d3eb2c1157c6a68a9506d4024e0ed.
  The user corrected KEY06 to3 bytes; wheel size uses inches x10 and ratio x10.
- MSVC x64/x86:19 codec groups, service contracts, C++ linkage, baremetal examples
  and Luban UART mocks pass. New tests cover all received widths0..255, all value types,
  repeated value IDs, reserved bits, invalid parameter types, callback unlock/commit order
  and repeated active/idle notifications without invented sequence deduplication.
- Legacy portable x64 C/C++15-group regression passes.
- Default WinForms V1.15 builds;93 self-tests, UI smoke flows and embedded x86 runtime pass.
  Typed input tests include signed minima, UINT64 maximum and252-byte raw value limits.
- CANBox empty child versions are displayed as disconnected and replace the cached version.
- No physical UART validation, D21 build or firmware change is claimed.

## 2026-12-14 - Vehicle fault code (0.7.0)

- MSVC x86/x64 codec and service tests pass, including a fixed little-endian frame,
  all KEY21 widths, repeated fields, and a snapshot change to the fault level alone.
- The legacy portable x64 C/C++ tests pass against the shared codec.
- Windows V1.16 builds and passes 94 self-tests, UI checks, and the embedded x86
  runtime test. These checks used software simulation.

## 2026-12-14 - Signed fault codes (0.8.0)

- Windows x86/x64 C/C++ and legacy portable x64 checks pass for signed KEY21
  round trips, including INT32_MIN, INT32_MAX, and negative values in snapshots.
- V1.17 passes 94 self-tests, UI checks and the embedded x86 runtime test.
  The tester accepts negative decimal codes and preserves the hex representation.
