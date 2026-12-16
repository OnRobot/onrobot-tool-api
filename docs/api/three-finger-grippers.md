<a id="3fg15-and-3fg25-api--evaluation-only"></a>

# 3FG15 and 3FG25 API (evaluation only)

Use `ThreeFingerGripper` to command a diameter or an encoder angle. Only
conventional control is available, and only for evaluation. Opening the
connection checks the product and reads its diameter limits. See
[supported devices](../supported-devices.md).

## Diameter coordinates

| Coordinate | Meaning |
|---|---|
| Centre diameter | Diameter between fingertip centres |
| External-grip diameter | Device-reported diameter used to grip around an object |
| Internal-grip diameter | Device-reported diameter used to expand inside an opening |

Use the selected grip type's limits from the connected device. Diameter is not
parallel jaw aperture; fitted fingers and tip offset affect these coordinates.

## Mounted-finger settings

`fingerSettings()` reads all four `ThreeFingerSettings` fields from the device.
`configureFingers(settings, policy)` checks the supplied fields and leaves omitted
fields unchanged. Supply at least one field. The default policy is
`ConfigurationMismatchPolicy::Update`; `Reject` reports a mismatch without writes.
Matching settings cause no writes under either policy.

| Field | Accepted values |
|---|---|
| `finger_length_mm` | 0.1-6553.5 mm, in steps of 0.1 mm |
| `finger_height_mm` | 0.1-6553.5 mm, in steps of 0.1 mm |
| `fingertip_position` | Mounting position 1, 2 or 3 |
| `fingertip_diameter_mm` | 0.02-1310.7 mm, in steps of 0.02 mm |

These are numeric encoding ranges, not approved physical assemblies. Choose
settings that describe the fitted fingers and check clearance for your application.
The SDK does not impose stock-finger CAD limits. All requested values must be
finite and exactly representable at the stated resolution. Invalid requests
fail before device I/O; values are never clamped.

Before updating settings, unload the gripper and wait for it to be idle.
Check that `busy`, `grip_detected` and `force_grip_detected` are all false.
Use one caller and make one call at a time.

The SDK writes only differing fields, one at a time. It reads each field back
after writing, then checks the complete settings and native limits. On success,
it refreshes external/internal command bounds and diameter conversion. A lower
external limit of zero is valid when the fingertips are wider than the minimum
centre diameter. Calibration and power settings are not changed.

`ThreeFingerConfigurationReport` contains `requested`, `before`, `observed`,
`before_valid`, `observed_valid`, `writes_attempted`, `writes_acknowledged` and
`status` (`Matched` or `Updated` on success). `ThreeFingerConfigurationError`
derives from `DeviceError` and retains the report through `report()`.
`observed_valid` means the latest settings read succeeded, not that it matched
or that the limits were valid. A write without acknowledgement may still have
changed the device. Updates are not atomic and failed changes are not rolled back.

Once the SDK starts checking the device settings, any failure or rejected
mismatch blocks both motion methods until `configureFingers()` succeeds again.
`stop()` remains available; no automatic Stop or motion is sent. Reading settings
or state alone does not clear this block. Correct the cause and inspect the
reported partial result. Call `configureFingers()` with the intended settings
and check that it succeeds before sending new motion.

## Commands

Both diameter and encoder-angle commands support `Grip`, `Move`, `FlexGrip`
and `PowerFlexGrip` modes.

| Parameter | Unit | Valid range |
|---|---|---|
| `grip_type` | Not applicable | `External` or `Internal` |
| `diameter_mm` | mm | Device-reported range for the selected grip type |
| `encoder_angle_rad` | rad | 0-65.535; choose a target appropriate for the device |
| `force_percent` | % | 1-100; a percentage, not a force in newtons |

Before running the example, replace the host and target with values verified
for your installation. Secure the gripper, clear its workspace and provide an
independent means of stopping the equipment. The example sends Stop after
the diameter command; it does not wait for the fingers to reach the target.

```cpp
#include <onrobot_tool_api/three_finger_gripper.hpp>

int main()
{
    onrobot::ThreeFingerGripper gripper(
        onrobot::Model::ThreeFG25, onrobot::tcp("192.168.1.1"));
    gripper.moveDiameter({
        onrobot::ThreeFingerGripType::External,
        onrobot::ThreeFingerDiameterCommand::Move,
        75.0,
        25.0 });
    gripper.stop();
}
```

## State and diagnostics

`state()` returns busy, grip-detected, force-grip-detected, calibration-valid
and grip-lost flags; centre/compensated/external/internal diameter; force
percentage; angle values; diameter limits; fingertip-position setting and raw
status. Field suffixes identify mm, rad and rad/s.

`force_percent` reports the last force target, not measured contact force.
`grip_detected` can also mean that movement was obstructed, including when the
fingers touch each other. Check `force_grip_detected` for the separate device
force-grip status. Neither flag measures the holding force.

`diagnostics()` adds voltage, current, temperature, fingertip offset and
boost-power limit, with validity flags. Use diagnostics to read temperature and
current; `ThreeFingerState` has no fields for them. The current API does not expose
3FG firmware identity. See [diagnostics](../diagnostics.md).

Invalid arguments, connection, timeout, protocol and device failures throw
`DeviceError`.
