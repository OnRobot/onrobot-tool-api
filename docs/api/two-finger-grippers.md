# 2FG7 and 2FG14 API

`TwoFingerGripper` provides conventional and realtime control for 2FG7 and
2FG14. The constructor connects, checks the model and reads its current limits.
See [supported devices](../supported-devices.md) for realtime compatibility.

## Width coordinates

| Coordinate | Meaning |
|---|---|
| External width | Gap between the inner contact faces; use it to grip around an object |
| Internal width | Distance between the outer contact faces; use it to grip inside an opening |
| Task aperture feedback | External width, even during a conventional internal grip |
| Raw width | Mechanism width used by `gripRaw()` |

Read `limits()` for the fitted fingers and the selected grip direction.
Conventional commands support both directions, whether the fingers are mounted
inward or outward. The [session](parallel-gripper-session.md#conventional-internal-grip)
defaults to external grip; pass `GripType::Internal` for an internal grip.
Realtime commands use external grip only.

Use `fingerSettings()` to read how the gripper is configured. To check a
configuration without changing it, use `configureFingers()` with
`ConfigurationMismatchPolicy::Reject`. See [mounted-finger settings](parallel-gripper-session.md#mounted-finger-settings)
before requesting an update.

## Conventional control

These limits apply to direct `grip()` and `move()` calls. For an internal
grip through a session, supply a positive force instead of zero.

| Parameter | Unit | Valid range |
|---|---|---|
| `width_mm` | mm | Device-reported limits for the selected grip type |
| `force_n` | N | Zero selects the device minimum; otherwise at least 20 N on 2FG7 or 40 N on 2FG14, up to the reported conventional force limit |
| `speed_percent` | % | 1-100; the device's percentage setting, which is not a linear mm/s scale |

Before running a motion example, replace the host and target with values verified
for your installation. Secure the gripper, clear its workspace and provide an
independent means of stopping the equipment. Support the workpiece before
stopping or releasing a grip.
The example requests an external grip and then Stop. It does not wait for contact.

```cpp
#include <onrobot_tool_api/two_finger_gripper.hpp>

int main()
{
    onrobot::TwoFingerGripper gripper(
        onrobot::Model::TwoFG7, onrobot::tcp("192.168.1.1"));
    gripper.grip(onrobot::GripType::External, 50.0, 40.0, 60.0);
    gripper.stop();
}
```

For an internal grip with `grip()` or `move()`, pass
`GripType::Internal` and the target outer span. `move()` accepts the same
values in `MoveCommand`. `open()` and `close()` use
the device-reported external-width endpoints, maximum conventional force and
100% speed; use `grip()` or `move()` when selecting force and speed explicitly.

### Conventional speed profiles

The SDK converts the 2FG speed percentage to an estimated peak aperture speed
in mm/s for a full opening or closing movement. It uses the requested force,
the current device force limit and a calibration selected automatically for
the connected device:

```cpp
#include <onrobot_tool_api/two_finger_gripper.hpp>
#include <onrobot_tool_api/model_capabilities.hpp>

int main()
{
    onrobot::TwoFingerGripper gripper(
        onrobot::Model::TwoFG7, onrobot::tcp("192.168.1.1"));
    const auto calibration = gripper.velocityCalibration();
    const auto limits = gripper.limits();
    if (!calibration.has_value()) {
        return 0;
    }
    const auto speed = onrobot::conventionalVelocityMmS(
        onrobot::Model::TwoFG7,
        *calibration,
        onrobot::ConventionalVelocityDirection::Fastest,
        40.0, limits.maximum_force_n,
        50.0);
    const auto percentage = onrobot::conventionalSpeedPercentForVelocity(
        onrobot::Model::TwoFG7,
        *calibration,
        onrobot::ConventionalVelocityDirection::Fastest,
        40.0, limits.maximum_force_n,
        80.0);  // 80 mm/s
    if (!speed.has_value() || !percentage.has_value()) {
        return 0;
    }
    return 0;
}
```

Check `velocityCalibration()` before calling either converter. If the device
configuration is unknown or has no calibration, the converter returns no value.
Do not substitute another calibration. You can still send percentage commands.

Use `ConventionalVelocityDirection::Fastest` to select whichever estimated peak
speed is higher: opening or closing. To convert a speed back to a percentage,
the SDK selects the largest whole percentage whose estimated peak stays at or
below the requested speed.

A requested speed above the estimated maximum selects 100%. A request below
the estimated minimum selects 1%, which is expected to move faster than requested.
The requested speed must be greater than zero and must not be NaN or infinity.
Invalid arguments or an unsupported configuration return no value.

The estimates come from tests on representative unloaded grippers. They are not
certified speed limits. You can also send native `speed_percent` commands.

## State and diagnostics

`state()` returns `busy`, `grip_detected`, `not_calibrated`,
`linear_sensor_error`, external/internal width, raw linear mechanism position,
raw motor width, signed force and `raw_status`. Widths are mm; force is N.
`limits()` supplies width limits and conventional/realtime force ceilings.

Closing into an object gives **negative** force feedback; opening into an
object gives **positive** feedback. The command takes a force magnitude, not
this signed measurement. Use the absolute value only for an unsigned display.

`diagnostics()` adds electrical readings, temperature, status and statistics,
with validity flags. See [diagnostics](../diagnostics.md).

## Realtime control

| Command | Fields in constructor/aggregate order |
|---|---|
| `RealtimePositionCommand` | Aperture (mm), maximum velocity (mm/s), closing force (N) |
| `RealtimeVelocityCommand` | Signed aperture velocity (mm/s), closing force (N) |
| `RealtimeForcePositionCommand` | Aperture (mm), closing force (N), maximum approach velocity (mm/s) |
| `RealtimeForceVelocityCommand` | Closing force (N), signed approach velocity (mm/s) |

Position must stay within the current external-width limits. Maximum approach
velocity is 0-300 mm/s; signed velocity is -300-300 mm/s. Positive velocity
opens and negative velocity closes.

Choose the force target for the connected model and firmware:

- On 2FG7 firmware 1.0.34 and newer, opening ignores force. Non-opening requests
  below 30 N, including zero, execute at 30 N. Negative targets are rejected.
- On earlier supported 2FG7 firmware, use at least 30 N.
- On 2FG14, use at least 40 N.

Do not exceed the current realtime force limit from `limits()`. If no positive
ceiling is reported, the SDK uses 95 N for 2FG7 or 196 N for 2FG14.
To release a force hold with a position command, set a target more than 1 mm
above the current aperture. Use Stop to stop motion.

The example below sends one position command with all required arguments, then
Stop. `realtimeCycle()` performs one synchronous command/feedback transaction;
it does not create or refresh a loop.

```cpp
#include <onrobot_tool_api/two_finger_gripper.hpp>

int main()
{
    onrobot::TwoFingerGripper gripper(
        onrobot::Model::TwoFG7, onrobot::tcp("192.168.1.1"));
    const auto feedback = gripper.realtimeCycle(
        onrobot::RealtimePositionCommand{ 50.0, 5.0, 40.0 });
    gripper.stop();
    return feedback.not_calibrated || feedback.linear_sensor_error ? 1 : 0;
}
```

The returned feedback contains task aperture/velocity, raw
mechanism position, signed measured force and status from the same exchange.
Use the explicit Stop API to leave realtime control, not a zero-force command.
For a managed loop, command watchdog and recovery, use
[`ParallelGripperSession`](parallel-gripper-session.md).

## Supply power

`powerStatus()` reports supply power, `maximum_force_n` for conventional grips
and `maximum_realtime_force_n` for realtime control. The ceilings are distinct;
validate against the one for the selected control mode.

`setSupplyPower()` accepts 14-48 W and verifies the result. The setting returns
to 14 W after a power cycle; apply another budget again when required. A session
can reapply its configured budget after every connection. Select a budget
appropriate for your supply and application; the ROS launch defaults to 48 W.

Invalid arguments, connection, timeout, protocol and device failures throw
`DeviceError`. Grip detection is not calibrated force tracking or a guarantee
of retention; validate the force and workpiece in your application.
