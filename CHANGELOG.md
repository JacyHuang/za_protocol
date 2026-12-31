# Changes

## Unreleased

- Add tire, oil, oil filter and cabin filter maintenance mileage reports
  (CMD01 keys 0x26–0x29) and UINT32 parameters (CMD05/KEY05 IDs 0005–0008).
  Rebuild C consumers with the new vehicle and master structs. Master
  snapshot masks are now 16 bits, with the original eight bits unchanged.
- Support reset reason notifications (CMD05/KEY06 ID 0006) for software,
  upgrade, forced and unknown resets. The library performs no reset.

- Update CMD01/KEY02 gear codes. D1 now uses 0x04, D2 uses 0x05 and L uses
  0x24. D, S, M and L each have ten numbered gears. Rebuild consumers with
  the new constants. Use `za_proto_gear_name` or `NativeCodec.GearName` for labels.
- Identify the yellow master warning in CMD01/KEY19 at B1.bit5. All of
  CMD01/KEY18 byte B4 is reserved.
- Distinguish clearing trip A and trip B in CMD05/KEY06 event 0001.
  Event 0005 selects the default display, trip A or trip B.
- Accept four-byte A and eight-byte A/B trip energy reports in CMD01/KEY0D.
  Both values use tenths. A four-byte report clears the prior B value.
  Rebuild C consumers with the new `za_proto_vehicle_t.trip_energy_b` member.

## 0.18.0 - 2026-12-21

- Add `ZA_PROTO_EVENT_CLEAR_TOTAL_DISTANCE` (CMD05/KEY06, ID 0004).
  Use state 1 for active and 0 for idle. Each notification reaches the event
  callback without modifying the KEY05 total distance or CMD01 vehicle snapshot.

## 0.17.0 - 2026-12-19

- Support UTC time (ID 0003) and total distance (ID 0004) in CMD05/KEY05.
  Both carry raw little-endian UINT32 values. Send them with `za_proto_master_u32_item`.
- Track all four parameter IDs independently in the master snapshot and validate
  the expected type and length for each known ID. Rebuild C callers with the
  expanded master and service structures.

## 0.16.0 - 2026-12-19

- Require a two-byte little-endian battery or fuel level in CMD01/KEY0F.
  The service marks the field invalid for other lengths or values above 1000.
  For example, 850 is encoded as `0F 02 52 03`.

## 0.15.0 - 2026-12-19

- Decode the optional second trip distance in KEY0B and both KEY0F level widths.
  Check the reported length to distinguish the two formats. Rebuild C callers
  with the new vehicle and service layouts, including the widened 16-bit level.
- Apply the documented 10× scale to estimated range (KEY0E) and add dynamic
  consumption (KEY25). Snapshots retain the raw values.
- Add Bluetooth and projection connection events to CMD05/KEY06. The master
  helper accepts states 0 through 3 for projection ID 0003.

## 0.14.0 - 2026-12-15

- Add the KEY1B backlight-on button at 0x28. Screen-off keeps its own ID, 0x1D.

## 0.13.0 - 2026-12-15

- Document the 10× speed scale for KEY01 and KEY24. KEY1D set speed inherits the same scale.
- Expose `ZA_PROTO_SPEED_SCALE` for displays. C decoding and snapshots retain the wire values.

## 0.12.0 - 2026-12-15

- Add vehicle KEY24, a two-byte little-endian average speed value.
- Keep average speed and instantaneous speed in separate snapshot fields.
- Expand the vehicle length and age arrays to 36 entries. Rebuild C callers against the updated headers.

## 0.11.0 - 2026-12-15

- Add the KEY1B phone screen button at 0x27.
- Clarify that 0x04 and 0x05 also represent left and right rotation.

## 0.10.0

- Extend KEY1B button IDs through 0x26 for voice, screen selection, backlight and camera controls.
- Name 0x17 `ZA_PROTO_BUTTON_MEDIA_SCREEN` and retain the previous constant as an alias.

## 0.9.0

- Add the KEY1B button IDs 0x01 through 0x19 and five action constants.
- Document how projects can route button events to local UI, Bluetooth or phone projection.
- Cover delivery of different button IDs, repeat suppression and passthrough of unknown codes.

## 0.8.0 - 2026-12-14

- Read and expose KEY21 fault codes as signed INT32 little-endian values.
- Recompile callers of the vehicle API and update signed comparisons. The KEY remains 7 bytes.

## 0.7.0 - 2026-12-14

- Decode vehicle KEY21 as 7 bytes: fault level (U8), type (U16LE), and code (U32LE).
- Expose BMS and motor controller type constants. Preserve unknown types and raw codes.
- Validate the new width in vehicle snapshots and track changes to all three fields.
- Recompile C callers for the expanded vehicle struct. The .NET framing ABI remains 2.

## 0.6.0 - 2026-12-07

- Sync latest DOCX: CMD05 KEY04 64-bit function switches, KEY05 typed values, KEY06 3-byte event notifications.
- Preserve nine BYTE/INT/UINT wire types, exact scalar widths and unknown IDs/raw bytes; wheel size is inches x10, ratio x10.
- Add borrowed value/event decoders, master snapshots for switches and known UINT16 parameters, and unlocked on_master_event callbacks.
- Events have no sequence field: deliver every valid notification without state dedup or implicit clear/ACK/retry.
- Empty sub-MCU versions now explicitly mean disconnected from the main MCU; cached empty updates clear stale versions.
- Add width0..255/type/boundary and service ordering regressions. Rebuild C callers for expanded structs; .NET ABI remains2.

## 0.5.0 - 2026-12-04

- Add CANBox KEY05: sub-MCU ID01..FF followed by0..254 raw version bytes.
- Add za_proto_canbox_sub_mcu_decode borrowed views; base CANBox metadata remains separate.
- Add optional caller-owned per-ID version slots and za_proto_service_get_sub_mcu snapshots.
- Full caches retain existing IDs, count drops and still refresh known IDs. No heap or platform dependency added.
- Validate IDs, all received lengths, binary data, multiple IDs, repeated updates, empty versions and cache bounds.
- Service configuration/stat layouts change; rebuild C callers. Fixed-width .NET ABI remains2.

## 0.4.0 - 2026-12-04

- Sync corrected DOCX: CMD05 master notifications use4-byte heartbeat count,4-byte interval and1-byte startup status.
- Add za_proto_master_decode and za_proto_service_get_master with validity, per-field age and change metadata.
- Add vehicle KEY23 day/night mode and expand vehicle arrays to35; rebuild all C callers.
- Heartbeat scheduling and startup-triggered CANBox reporting remain project responsibilities; UART port is unchanged.
- Add fixed vectors, all received widths0..255, startup repeat and day/night regression checks. Fixed-width .NET ABI remains2.

## 0.3.0 - 2026-12-03

- Sync the current DOCX and root PROTOCOL.md: vehicle KEY22 charging and CMD04/KEY01 lux.
- Decode charging state plus independent uint32 mV/mA values; FFFFFFFF means unavailable only for these measurements.
- Add za_proto_sensor_decode and za_proto_service_get_sensor with validity, age and change metadata.
- Expand vehicle lengths/age arrays to34; callers must rebuild all C users. Fixed-width .NET ABI remains2.
- Add charging/lux golden frames, every KEY width0..255, boundary and service regression checks.

## 0.2.0 - 2026-11-23

- Grouped public headers, functions, types and constants under za_proto/ZA_PROTO.
- Classified state/TX APIs as za_proto_service_* and UART APIs as za_proto_port_*.
- Namespaced the .NET bridge as za_proto_dotnet_* and updated its ABI to2.
- Added root PROTOCOL.md converted from the latest DOCX, Chinese README and migration notes.
- Preserved current wire format and retained za_common's different legacy protocol untouched.

## 2026-11-23 - UART-only platform port

- Replaced the combined RT-Thread layer with a pure C za_proto_port UART contract.
- Added port/luban_lite for UART init/close/read/write/RX notification only.
- Moved receiver scheduling, semaphores, state/TX locks and clock into lihang_meter.
- Split core and selected-port SCons integration; kept UI/upgrade APIs and behavior.
- Added independent UART tests and a regression of the actual project RX runtime.
- Melis remains a future HAL integration; no placeholder port was added.

## 2026-11-23 - desktop reuse and portability verification

- Added optional fixed-width C ABI/.NET bindings without UI or chip dependencies.
- Windows host calls the shared C codec for CRC, framing, TLVs and stream parsing.
- Kept legacy portable entry points as forwarding adapters in the host project.
- Verified MSVC/.NET x86/x64, freestanding RV32/RV64 compilation and sanitizer tests.
- Recorded new-platform contracts and verification limits in PORTABILITY.md.

## 0.1.0 - 2026-11-17

- Extracted common C99 codec and33-key typed model from Windows portable code.
- Added latched state, validity/age/change metadata, ordered button queue or callback.
- Added no-heap service and unified TX sequence, short-write/error handling.
- Added independent RT-Thread UART port with board-configuration preservation.
- Kept lihang_meter UI mapping, trip business rules and USB upgrade in the product.
- Added service and threaded RT-Thread mock regressions alongside codec vectors.
