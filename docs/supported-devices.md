# Supported devices

Use this table to choose a gripper and control mode. The [HEX sensor](api/hex-sensor.md)
measures force and torque; it does not command motion.

| Model | Conventional control | Realtime position | Realtime velocity | Realtime force control | Realtime requirement |
|---|---|---|---|---|---|
| 2FG7 | ✅ | ✅ | ✅ | Position or velocity approach | 1.0.33 |
| 2FG14 | ✅ | ✅ | ✅ | Position or velocity approach | 1.1.21 |
| RG2 | ✅ | ✅ | ✅ | ❌ | 1.0.10 |
| RG6 | ✅ | ✅ | ✅ | ❌ | 1.0.10 |
| RG2-FT | ✅ | ✅ | ✅ | Closing after contact | Compute Box TCP |
| 3FG15 | ✅\* | ❌ | ❌ | ❌ | N/A |
| 3FG25 | ✅\* | ❌ | ❌ | ❌ | N/A |
| VG10 | ✅\* | ❌ | ❌ | ❌ | N/A |
| VGC10 | ✅\* | ❌ | ❌ | ❌ | N/A |
| VGP20 | ✅\* | ❌ | ❌ | ❌ | N/A |

✅ Supported · ❌ Not available · \* Evaluation only.
N/A: no realtime firmware requirement because realtime control is not supported.
2FG7 and 2FG14 support conventional external and internal grip. All 2FG
realtime commands use external grip. RG2 and RG6 accept a force target for
position control but do not measure grip force.

## Firmware compatibility

The version numbers for 2FG7, 2FG14, RG2 and RG6 are minimums. The SDK also
accepts newer versions. It checks the device identity and responses; it does
not require a particular build hash. See the [2FG API guide](api/two-finger-grippers.md)
for the force behavior available from 2FG7 firmware 1.0.34.

The conventional 3FG API is available for evaluation only. It validates product
identity and reads diameter limits, but does not provide realtime control or
firmware identity through the current 3FG API.

[RG2-FT](api/rg2ft-gripper.md) requires Compute Box TCP with the Single
unit. Direct RTU is not supported. With compatible firmware, a closing position
or velocity command can regulate force after contact. There is no separate
force-approach command. Tested with backpack firmware 2.27. The SDK checks the hardware identifier and
motion feedback. The connection does not report the backpack firmware revision.

[VG10/VGC10](api/vacuum-grippers.md) provide separate channel vacuum commands,
not jaw position or force commands. Both have been checked over Compute Box
TCP. Direct RTU still needs physical verification.

[VGP20](api/vgp20-gripper.md) provides a separate four-channel API over Compute
Box TCP, with device-reported grip and release status. Direct RTU is not supported.

## Standalone force/torque sensors

[HEX](api/hex-sensor.md) has an evaluation API for force/torque readings and
explicit zero/unzero operations over Compute Box TCP. The connection identifies
the HEX family but cannot distinguish E from H. E/H selection is caller-supplied;
it is not verified device identity. Direct RTU is not supported.

## Timing

The parallel-gripper capability profiles permit requested realtime exchange
rates up to 500 Hz for 2FG7, 2FG14, RG2 and RG6, and up to 100 Hz for RG2-FT.
These are not guaranteed sensor update rates or hard realtime deadlines.
For 2FG and RG on a suitable RTU connection, start at 200 Hz. For RG2-FT
on Compute Box TCP, start at 50 Hz. Check the session's cycle and missed-deadline
counters; transport latency and operating-system scheduling affect the result.

The device exchange period, your command refresh period and any ROS controller
or state-publication rates are separate settings. See
[parallel session configuration](api/parallel-gripper-session.md).
