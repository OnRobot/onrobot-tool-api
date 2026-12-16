# Diagnostics and device telemetry

On 2FG, RG2/RG6 and 3FG grippers, use `diagnostics()` for status and
troubleshooting. Use the motion-state methods to follow movement. Do not call
these synchronous diagnostic methods from a hard realtime callback.

Every numeric `DiagnosticValue` has a `valid` flag. Check it before using the
value: an invalid value means the reading is unavailable, not that it is zero.
`DiagnosticProvenance` tells you where the value came from. `CommandDerived`
means it came from a command rather than a sensor.

With a session, use `ParallelGripperSession::snapshot()` to read the cached
diagnostics. The session reads diagnostics at the configured interval using
its existing device connection.

For RG2-FT, use `state()` to read both fingertips. Use `feedback()` to
read motion and IMU data in the same response. The
[RG2-FT guide](api/rg2ft-gripper.md#values-validity-and-freshness)
explains which readings you can use. For evaluation tools, see
[VG10/VGC10](api/vacuum-grippers.md), [VGP20](api/vgp20-gripper.md)
or [HEX](api/hex-sensor.md).

## Connection identity

`TwoFingerGripper::identity()` and `RgGripper::identity()` return the identity
read when the device connection was established. For a session you already
own, copy identity and numeric state together without another device read:

```cpp
onrobot::ParallelGripperState state;
onrobot::ParallelGripperIdentity identity;
if (session.trySnapshot(state, identity) && identity.valid) {
  // major/minor/build are numeric firmware version components.
  // Check state.received_at and state.session_state before using motion data.
}
```

This overload tries to acquire its lock once and returns without waiting. If
the lock is busy, both outputs stay unchanged. The session reads identity again
when it reconnects and marks it invalid during recovery or a session fault.
A valid identity describes the last established connection. Check the age of
motion feedback separately.

For 2FG devices, the result also includes board revisions, firmware CRC and five
32-bit source-hash words. Check each field's validity flag. Hash words are in printed
order: encode each as eight hexadecimal digits, retaining leading zeros.
RG supplies product code and firmware version; its unavailable board/CRC/hash
fields are not measurements. The current 3FG API does not provide firmware
identity. None of these fields is a unique device serial number.

## 2FG7 and 2FG14

`TwoFingerGripper::diagnostics()` reports the following information:

| Category | API fields | Units or meaning |
|---|---|---|
| Motion and grip state | status, external/internal width, limits, force, additional results | widths in mm; force in N; decoded status flags |
| Mechanism and device health | raw linear and motor width, 24 V/5 V electrical values, motor speed, counts, temperature | widths in mm; current in A; voltage in V; speed in RPM; temperature in °C |
| Realtime feedback | realtime external width, realtime velocity, realtime force | width in mm; velocity in mm/s; signed force in N |
| Power and force limits | supply power and force ceilings | power in W; force ceilings in N |
| Usage statistics | grip-on time, power cycles, grip cycles, grip-detected count | time in seconds; counters are device counters |

The normal and realtime force fields preserve the firmware sign convention:
closing into an object is negative and opening into an object is positive.
Command force is a magnitude for the selected grip direction. Do not copy
the sign of the measured force into the command. Use the absolute value of
feedback only for an unsigned display.
The status flags report whether the gripper is busy, has detected a grip, needs
calibration, or has a linear sensor error.

## RG2 and RG6

`RgGripper::diagnostics()` reports status bits, electrical values, temperature,
depth and width telemetry, fingertip offset, error code, and signed realtime
linear/angular velocity. `command_force_n` has `CommandDerived` provenance:
it reports the commanded force. RG2 and RG6 do not provide measured force
feedback, so do not display this value as contact force. The same status read
includes the safety-switch channels and safety DC-error flag. The 5 V,
safety-24 V, and plug-24 V readings are
reported in volts. `depth_acceleration_mm_s2` remains invalid because the
device does not supply that measurement; it must not be interpreted as zero.

## 3FG15 and 3FG25 (evaluation only)

`ThreeFingerGripper::diagnostics()` reports status flags, diameter and angle
telemetry, electrical values, temperature, diameter limits, fingertip offset,
boost-power limit, and the configured fingertip position. The force field is
`force_percent`, the last force target reported by the device. Its provenance
is `CommandDerived`; it is a percentage, not a contact-force measurement.

## ROS 2 publication

To publish RG2-FT readings in ROS, use the
[motion session](https://github.com/OnRobot/onrobot-ros2/blob/main/onrobot_rg2ft/README.md)
if you need control, or the standalone
[sensor collector](https://github.com/OnRobot/onrobot-ros2/blob/main/onrobot_rg2ft_sensor/README.md)
if you need only sensors. Do not run both on the same gripper.

The [ROS gripper state broadcaster](https://github.com/OnRobot/onrobot-ros2/blob/main/onrobot_gripper_controllers/README.md#diagnostics)
publishes `diagnostic_msgs/msg/DiagnosticArray` on `diagnostics` in the
gripper's namespace. Check the status level, diagnostic age and the typed
state's validity flags before using a reading. A cached value can remain in
the message as it ages. A configured firmware label is not an observed device
identity.
