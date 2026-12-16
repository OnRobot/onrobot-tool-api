# Parallel gripper session API

`ParallelGripperSession` manages commands, state, Stop and recovery over one
connection for 2FG7, 2FG14, RG2, RG6 and RG2-FT. Use the session for all
communication with that gripper. Do not open a second connection for direct
device calls. The session does not support 3FG or vacuum grippers.

## Configuration

| Setting | Default | Meaning |
|---|---:|---|
| `model` | `TwoFG7` | Select the connected model; use `Model::RG2FT` for RG2-FT |
| `connection` | TCP defaults | TCP or RTU on 2FG and RG; Compute Box TCP, Single unit only, on RG2-FT |
| `rg_motion_limits` | Not set | Required opening range in mm for RG2, RG6 and RG2-FT |
| `two_finger_supply_power_w` | Not set | Optional 14-48 W budget reapplied on each 2FG connection |
| `conventional_period` | 20 ms | Conventional state-polling interval |
| `diagnostic_refresh_period` | 1000 ms | Optional diagnostic refresh interval in conventional/idle operation |
| `realtime_period` | 2 ms | Requested realtime device exchange interval |
| `realtime_command_timeout` | 100 ms | Maximum time between commands in the [modes that need a refresh](#modes-and-command-refresh) |
| `maximum_consecutive_failures` | 3 | Failures before the session faults |

Periods, timeouts and the failure limit must be positive. To request 200 Hz,
set `realtime_period` to `std::chrono::microseconds{5000}`. This does not
configure a ROS controller's update or state-publication rate. Optional
diagnostics are cached during realtime exchanges; inspect their age separately.

For RG2-FT, **override the 2 ms default**. Set `realtime_period` to
10-50 ms and `conventional_period` to 50 ms or less. Start with 20 ms for
both. Set the opening limits for your fitted fingertips; the SDK applies no
offset and cannot write mounted-finger settings on this model. See the
[RG2-FT guide](rg2ft-gripper.md#rg2-ft-motion-sessions) for a complete example.

<a id="lifecycle-and-admission"></a>

## Starting, stopping and sending commands

### Mounted-finger settings

The optional constructor `ParallelGripperSession(config, fingers)` accepts a
`FingerConfigurationRequest`. For 2FG, set finger length, height and tip offset
in millimeters, and choose inward or outward mounting. RG supports its signed
tip offset only. Omitted fields remain unchanged. Values must match the device's
supported resolution.

Choose how to handle a difference between the requested and stored finger settings:

- `ConfigurationMismatchPolicy::Update`: while idle and unloaded, the session
  changes only the settings that differ. It checks the values read back and
  refreshes the limits.
- `Reject`: the session fails without writing settings when a mismatch exists.

Updates may remain on the device. Check the physical mounting yourself; the
session cannot verify it.

An optional aperture range can further restrict the live limits. The session
checks the settings again before activation and explicit recovery.

Use `fingerConfiguration()` or nonblocking `tryFingerConfiguration(report)` for
the outcome and connection-attempt number. On failure,
`FingerConfigurationError::report()` retains the attempted and acknowledged
writes, and any values read back.

A partial failure prevents control. Do not assume that earlier writes were
rolled back. A write without an acknowledgement may still have reached the
device. Reconnect after a partial failure.

The synchronous device APIs also provide `fingerSettings()` and
`configureFingers()`. Do not call them concurrently with motion.

### Session states and commands

| State | Meaning |
|---|---|
| `Configured` | Connected, command processing inactive |
| `Active` | Worker running; new commands can be accepted |
| `Recovering` | Reconnection and identity validation in progress |
| `Faulted` | Motion rejected; the fault remains until recovery succeeds |

| Method | Action |
|---|---|
| `activate()` | Sends Stop, refreshes state and starts the worker |
| `command(...)` | Queues a command; waits for a pending Stop to be applied before accepting new motion |
| `tryCommand(...)` | Returns without waiting; keep the command and retry if the result is `Busy` |
| `stop()` / `tryStop(...)` | Requests Stop; observe its applied sequence before treating it as acknowledged |
| `snapshot()` / `trySnapshot(...)` | Copies the latest cached state without another connection |
| `requestRecovery()` / `tryRequestRecovery(...)` | Requests explicit recovery from a fault |
| `deactivate()` | Sends a final Stop with its own sequence and waits for the worker to finish |

Accepting a command means it is queued. Check feedback to find out whether the
movement has finished: the applied command sequence, mode, recent measurements,
and busy/grip flags. Stop does not clear a fault. Make the installation safe
before requesting recovery, then send a new motion command after recovery
succeeds. A software acknowledgement alone does not prove the gripper has stopped.

If a fault, recovery or deactivation occurs while a motion call is waiting,
that call cannot start motion later, even after the session is activated again.
Send a new command after recovery succeeds. The waiting call reports `Cancelled`,
or `DeviceFault` while the fault remains. `tryCommand()` does not wait; each
retry is a new request from the caller.

## Observe recovery

`tryRequestRecovery(sequence)` returns `Accepted` only when the faulted session
queues a new recovery. `Busy` leaves the output sequence unchanged. Only one
recovery can be active; repeated `requestRecovery()` calls do not replace it.

Use `trySnapshot(state, identity, recovery)` with
`ParallelGripperRecoveryState` to copy state, identity and recovery status
together, without allocating memory or waiting. If it returns false, all outputs
are unchanged. The optional velocity-calibration overload also accepts this
recovery output.

Match `active_sequence` or `result_sequence` to the accepted request's sequence.
`phase` distinguishes `Queued` from `Running`. When the attempt ends, inspect
`result` and use `result_code` for the cause:

- `Succeeded`: the worker checked the connection and feedback. The session is
  active again with no motion command running.
- `Failed`: the fault remains. Resolve its cause before requesting another recovery.
- `Aborted`: the attempt did not finish. Shutting down the session aborts an
  unfinished recovery.

The last completed result remains available during later commands and recovery
attempts. Check the matching result; counters or elapsed time do not prove success.

## Modes and command refresh

The session sends Stop before switching between active modes. Whether a
realtime command needs a refresh depends on the model and mode:

| Mode | Command refresh timeout applies |
|---|---|
| 2FG realtime position/velocity and force approach | Yes |
| RG2, RG6 or RG2-FT realtime position | No; send Stop explicitly when leaving the mode |
| RG2, RG6 or RG2-FT realtime velocity | Yes, including a closing velocity with a force target |

When an applicable refresh timeout expires, the worker sends Stop and returns
to idle. Send commands regularly; setting the exchange period alone does not
refresh the command. See the [2FG realtime commands](two-finger-grippers.md#realtime-control)
for force targets, field order, units and live limits.

### Conventional internal grip

Pass `GripType::Internal` explicitly to
`command(direction, ParallelGripCommand{span_mm, force_n, speed_percent})`
or its nonblocking `tryCommand(direction, command, sequence)` counterpart.
The target is the distance between opposing **outer** contact faces. Force is
a positive magnitude. A smaller internal-span target contracts the fingers to
release an internal grip; `stop()` only stops motion and does not release it.

Mounting orientation and grip direction are independent. Use settings and limits
that match the mounted fingers. The overload without a direction continues to
use external aperture. RG internal grip and realtime internal grip are not
supported by this session interface.

Use `trySnapshot(state, contacts)` with `ParallelGripperContactState` to read
both spans coherently. `state.task_aperture_mm` remains the external span;
`contacts.internal_span_mm` is separate device-compensated feedback. Check each
validity flag, the primary sample sequence and `received_at`. The internal span
is unavailable during realtime exchanges. Internal limits are connection data,
not measurements, and are invalidated on fault or reconnection. Signed measured
force is preserved; selecting internal grip does not negate it.

<a id="process-image"></a>

## Reading the cached state

Check each validity flag and sample age before using a measurement.

| Group | Values |
|---|---|
| Session | Model, state, active mode, firmware compatibility and last error |
| Gripper | Aperture and limits, velocity, busy/grip flags and status. Force is signed measured force on 2FG, unavailable on RG2/RG6, and estimated closing force on RG2-FT. |
| Mechanism | Linear or angular position/velocity, distinct from task aperture |
| 2FG power | Supply power and separate conventional/realtime force ceilings |
| RG safety | Both safety switches and safety DC error |
| Diagnostics | Cached device readings, validity and source of each value |
| Timing | Sample time, sequences, cycles, missed deadlines, watchdog Stops, reconnects and cycle duration |

An invalid measurement is unavailable, not zero. Check `received_at` and
session state before using a saved snapshot. A faulted session can retain the
last accepted RG switch readings. These readings do not tell you whether
a switch is clear now. For the meaning and sign of RG2-FT force, see
[timing and force feedback](rg2ft-gripper.md#timing-and-force-feedback).

A temporary communication error clears after a successful state update. A
command-watchdog Stop remains in `last_error` until a new motion command is
accepted or explicit recovery succeeds. A latched fault always requires recovery;
restoring communication alone does not resume motion.

## RG2-FT sensor operations

For an RG2-FT session, `trySnapshot(motion, sensors)` copies motion and sensor
feedback from the same connection. Check each channel's freshness and validity.
If a settings read detects a motion fault, the session attempts Stop and
requires recovery. A failed tare alone does not indicate a motion fault.

Before requesting a bias change, Stop, wait for stationary idle feedback and
remove external loads. Use `tryRg2FtForceTorqueBias(true, sequence)` to request
zeroing, or `false` to remove bias. Poll `tryRg2FtSettingsState` for the matching
`result_sequence`.
Stop or shutdown interrupts the operation between device transactions. The
result distinguishes a rejected/cancelled request from an unconfirmed write.
An unconfirmed write leaves F/T readings unusable until another explicit
zero/unzero succeeds. Nothing is retried automatically. See the
[RG2-FT guide](rg2ft-gripper.md) for zeroing limits and confirmation semantics.

`tryRg2FtProximityOffsets(left_mm, right_mm, sequence)` queues an update of both
proximity offsets while stopped and idle. Values are finite, 0-3276.7 mm, with
0.1 mm resolution. Poll `tryRg2FtSettingsState` for that sequence's result.
Success confirms both active values, not storage across a restart. Failure
after a write leaves its outcome uncertain. Changing offsets does not zero
F/T or require usable proximity readings.

`tryRg2FtSensorSettings(settings)` copies the last settings without reading
the device. The worker refreshes them while idle, normally every 2 seconds,
and after a confirmed offset update. Check `received_at`. If the call returns
false, do not use its output: no readback may be available, the session may be
inactive or faulted, or its lock may be busy. The settings come from separate reads.

## Example

This example queues a command and then requests Stop; it does not wait for the
grip to finish. Commands run asynchronously. Use recent snapshots to check their
progress. Before running it, choose the host, force, speed and power for your
installation. Secure the gripper, clear its workspace and provide an independent
means of stopping the equipment.

```cpp
#include <onrobot_tool_api/parallel_gripper_session.hpp>

int main()
{
    onrobot::ParallelGripperSessionConfig config;
    config.model = onrobot::Model::TwoFG7;
    config.connection = onrobot::tcp("192.168.1.1");
    config.two_finger_supply_power_w = 48;
    config.realtime_period = std::chrono::microseconds{5000};

    onrobot::ParallelGripperSession session(config);
    session.activate();
    session.command(onrobot::ParallelGripCommand{ 50.0, 40.0, 60.0 });
    const auto state = session.snapshot();
    session.stop();
    session.deactivate();
    return state.last_error.empty() ? 0 : 1;
}
```
