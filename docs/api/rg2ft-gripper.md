# RG2-FT API

Connect one RG2-FT through a Compute Box over Modbus TCP using
`ModbusSlaveId::Single`. Direct RTU is not supported. Opening the connection
checks the device identity without moving the gripper or changing settings.

Use `Rg2FtGripper` for conventional motion and to read force, torque and
proximity at each fingertip. Use `feedback()` to read tilt and acceleration as
well. For realtime position or angular velocity control, including closing
force after contact, use a [motion session](#rg2-ft-motion-sessions).

For ROS control and RViz, see the
[RG2-FT package](https://github.com/OnRobot/onrobot-ros2/blob/main/onrobot_rg2ft/README.md).
The separate [sensor collector](https://github.com/OnRobot/onrobot-ros2/blob/main/onrobot_rg2ft_sensor/README.md)
is for sensor-only sessions. Do not run it alongside a motion session on the
same gripper.

Call SDK operations one at a time, from one caller. Only one application may
command the gripper. Connection, validation, communication and timeout failures
throw `DeviceError`. There is no automatic reconnect or command replay.

## Read the sensors

The [standalone C++17 example](../../examples/rg2ft_read_sensors/main.cpp) reads
both wrenches, both proximity distances, native width and busy/grip flags.
It never moves, sends Stop, zeroes sensors or changes device settings.

Install the [matching SDK packages](../installation.md). Build the installed
example in a writable directory. Replace the example address and port with
those of your Compute Box before the last command:

```bash
cmake -S /usr/share/doc/onrobot_tool_api/examples/rg2ft_read_sensors \
  -B "$PWD/rg2ft-example-build"
cmake --build "$PWD/rg2ft-example-build" -j2
"$PWD/rg2ft-example-build/rg2ft_read_sensors" --help
timeout 12s "$PWD/rg2ft-example-build/rg2ft_read_sensors" 192.168.1.1 502 50
```

The example defaults to 50 observations, with 20 ms between
reads. It accepts 1-500 observations and stops on the first communication error
or a 10 s observation deadline. Connection/read/write timeouts are 250 ms.
One in-flight operation can extend the deadline; sending, output and OS
scheduling are not hard realtime bounds. `timeout 12s` bounds the whole process.

| Exit code | Meaning |
|---|---|
| 0 | The requested reads finished. This does not mean that every sensor was usable. |
| 1 | A read failed or the observation deadline expired. |
| 2 | The arguments are invalid. |
| 124 | The external `timeout` command stopped the process. |

## Values, validity and freshness

`state()` returns an `Rg2FtState`. Left and right channels are independent:

| Field | Meaning |
|---|---|
| `left/right.force_torque.force_n` | Signed x, y, z force components in N |
| `left/right.force_torque.torque_nm` | Signed x, y, z torque components in Nm |
| `left/right.proximity.distance_mm` | Distance in mm after the user offset. It can be negative if the offset exceeds the measured distance. Check `proximity.usable()` before using it. |
| `native_width_mm` | Device-reported opening, in mm |
| `busy` | Device reports a motion in progress |
| `grip_detected` | Device reports a grip; not proof of safe payload retention |

The reported opening is the gap between the fitted fingertips. The SDK applies
no offset. Use this gap for both targets and motion limits.
Preserve each wrench's signs and components as reported. For a closing-force
estimate, use the motion snapshot's `force_n`. Do not add the two wrenches.

Each sensor has its own `valid`, `timed_out`, `status`, `source_token` and
`freshness`. Force/torque also has `warning`; a warning alone does not invalidate
it. Errors and unknown status conditions invalidate only the affected sensor.
Values remain available for diagnosis when invalid or stale. Do not replace
them with zero or use them for control.

Before using a sensor reading, check both its state and its age:

1. Check `usable()`. This means the status was valid and the host had observed a
   recent update at `received_at`. The first read establishes a baseline and is
   not yet usable.
2. For a stored copy, also check elapsed steady time since `received_at` and
   the sensor's `last_update_at`. The copy does not age automatically.

The example performs both checks and labels unusable readings `diagnostic-only`.
Repeated readings with the same token do not refresh `last_update_at`.
After an unexpected backward jump or a long gap, wait for a new forward
update. A token can wrap. Its change does not tell you how many samples your
application received.

The fingertip freshness timeout defaults to 100 ms. `setFreshnessTimeout()`
accepts 1-1000 ms, changes no device setting and discards tracking history.
A successful TCP read does not prove when the sensors acquired their values
or that they sampled at the same time. Use the response timestamp to check the
age of mechanical state.

`feedback()` also returns IMU data. Check `imu_available` before using
`orientation_wxyz` (tilt, in w, x, y, z order) or `acceleration_m_s2`
(native IMU axes, including gravity). The tilt and acceleration use different
axis conventions. Neither the quaternion nor the acceleration gives an
absolute heading. The SDK does not report angular velocity from the IMU;
`mechanism_velocity_rad_s` is the finger mechanism's speed.

## Move and Stop

The connection-only constructor disables `move()`. To enable it, supply
`Rg2FtMotionLimits` verified for your fitted fingers and application. Both
native-width limits must be finite, within 0-100 mm, with minimum below maximum.
They are command limits, not safety-rated limits.

Before calling `move({native_width_mm, force_n})`, read `state()` or
`feedback()`. Motion requires recent feedback with no gripper fault.
The target width must be finite and within your limits both before and after
rounding to 0.1 mm. The force target must be finite, no more than 40 N, and
round to at least 0.1 N. It is a request, not a measured force.
A new target can replace a move in progress. To stop, call `stop()` explicitly.

Before calling this helper, secure the gripper, clear the travel, support any
workpiece and provide an independent means of stopping the equipment. Supply
your verified limits and target. The observation phase lasts up to 3 s plus an
in-flight response and scheduling delay. Connection, command and Stop calls use
their configured timeouts separately. The helper reports an observed
busy-to-idle cycle, not verified target accuracy or physical standstill:

```cpp
#include <onrobot_tool_api/rg2ft_gripper.hpp>
#include <chrono>
#include <string>
#include <thread>

bool moveAndObserveCycle(const std::string &host, uint16_t port,
                         onrobot::Rg2FtMotionLimits limits,
                         onrobot::Rg2FtMoveCommand target)
{
    using namespace std::chrono_literals;
    using Clock = std::chrono::steady_clock;
    onrobot::Rg2FtGripper gripper(onrobot::tcp(
        host, port, onrobot::ModbusSlaveId::Single, {250, 250, 250}), limits);
    const auto initial = gripper.feedback();
    if (initial.sensors.busy || initial.gripper_faulted) return false;
    gripper.move(target); // Command acknowledgement only.
    const auto deadline = Clock::now() + 3s;
    bool observed_busy = false;
    while (Clock::now() < deadline)
    {
        const auto state = gripper.state();
        if (Clock::now() >= deadline) break;
        observed_busy = observed_busy || state.busy;
        if (observed_busy && !state.busy) return true;
        std::this_thread::sleep_for(20ms);
    }
    gripper.stop(); // Acknowledgement does not prove standstill.
    return false;   // Completion was not observed; do not replay automatically.
}
```

`move()` returns after acknowledgement, not after movement. Initial idle,
same-position commands and motion too short to observe cannot prove completion.
`stop()` works while busy and on a connection without motion limits. On failed
write acknowledgement, the command outcome is unknown and the connection closes.
If this helper throws, use the independent stop as needed; reconstruct and
inspect state before deciding on any further command. Disconnecting or destroying
the object does not stop the gripper.

## RG2-FT motion sessions

A session checks the hardware identifier and recent gripper feedback before
accepting commands. It uses one worker for commands and sensor reads. A sensor
error affects that sensor; a gripper fault or stale gripper feedback stops motion
and requires explicit recovery. Stop never clears a fault or replays a target.

Choose the command by the motion you need:

| Realtime command | Travel | Force target |
|---|---|---|
| `Rg2FtRealtimePositionCommand` | Target fingertip gap in mm, within your configured limits | Positive, up to 40 N, and must round to at least 0.1 N. Use 3-40 N for closing force control after contact. |
| `Rg2FtRealtimeVelocityCommand` | Finger mechanism speed in rad/s, positive to open and negative to close. Maximum magnitude: 67.4°/s (about 1.176 rad/s). | Zero for speed only, or 3-40 N for closing force control after contact. |

The SDK forwards the force target. It cannot verify the force-control firmware
revision or guarantee that the measured force equals the target. Opening or
sending Stop ends a force hold. While closing, you can send a new force target.
Small position changes may fall within the gripper's positioning tolerance.
The conventional `speed_percent` field has no effect on this model.

Refresh a velocity command before `realtime_command_timeout` (100 ms by
default), or the session sends Stop. A position command does not need that
refresh. Send Stop explicitly when finished.

The example queues **one** position command and then Stop. It illustrates the
calls, not a completed grip. Before calling it, clear the workspace, support
the workpiece, and choose limits and a target for your installation.

```cpp
#include <onrobot_tool_api/parallel_gripper_session.hpp>
#include <chrono>
#include <string>

void showSessionCalls(const std::string &host, onrobot::RgMotionLimits limits,
                        onrobot::Rg2FtRealtimePositionCommand target)
{
    using namespace std::chrono_literals;
    onrobot::ParallelGripperSessionConfig config;
    config.model = onrobot::Model::RG2FT;
    config.connection = onrobot::tcp(host);
    config.rg_motion_limits = limits;
    config.conventional_period = 20ms;
    config.realtime_period = 20ms;
    onrobot::ParallelGripperSession ft_session(config);
    ft_session.activate();
    ft_session.command(target);
    ft_session.stop();
    ft_session.deactivate();
}
```

To observe motion, check the applied command sequence, reported opening and
busy/grip flags. A queued or acknowledged command alone does not prove that
the gripper moved or that it holds the workpiece.

### Timing and force feedback

Motion feedback has a separate 500 ms timeout. To change it, construct the
session with `Rg2FtSessionOptions{750ms}`, for example. The allowed range is
100-1000 ms. Direct callers use `setMotionFeedbackTimeout()`. A longer timeout
allows more network delay but also delays host detection of missing feedback.
It does not change fingertip freshness, device safety checks or the velocity
command timeout.

Start at 50 Hz. The session accepts 20-100 Hz (a 10-50 ms period). A TCP
response does not mean that each sensor took a new measurement.
`trySnapshot(motion, sensors)` copies motion and sensor state together,
without another connection. Read `force_n` only when `force_valid` is true.
This is an estimate of closing force in newtons, positive when squeezing an object.
With both fingertips usable, `force_n` is `(right Fz - left Fz) / 2`.
With one usable fingertip, it is that fingertip's reading: `-left Fz` or
`+right Fz`. If neither is usable, `force_valid` is false. The estimate is
also unavailable while a zero or unzero operation is unconfirmed. The Compute
Box forwards the request to the gripper. The gripper applies the baseline to
its fingertip readings; do not subtract it again or add it to the force target.
Both full fingertip wrenches remain available separately.

## Explicit zero and unzero

Zero sets the current force/torque readings as the baseline. Unzero removes
that bias. **Check that the gripper is unloaded and stationary before either
operation.** An idle flag alone cannot establish this. Opening a connection
does not zero the sensors. Request zero explicitly, never just because the
application started or while the gripper is holding a workpiece.

Call only the function matching your intended action:

```cpp
#include <onrobot_tool_api/rg2ft_gripper.hpp>
#include <chrono>

onrobot::Rg2FtState zeroUnloadedStationary(onrobot::Rg2FtGripper &gripper)
{
    return gripper.zeroForceTorque({std::chrono::milliseconds(2000), 500});
}

onrobot::Rg2FtState unzeroUnloadedStationary(onrobot::Rg2FtGripper &gripper)
{
    return gripper.unzeroForceTorque({std::chrono::milliseconds(2000), 500});
}
```

Both calls require healthy advancing force/torque channels before writing once.
They reject busy or unhealthy state. Confirmation checks the exposed **left-only
bias readback** and further updates on both channels: ten distinct updates each
for zero, one each for unzero. Success cannot independently confirm the right
bias setting or calibration accuracy. Returned values are actual readings, not
substituted zeros. Calling zero again requests a new zero; unzero removes bias
and does not restore a previous calibration.

`Rg2FtBiasWait` bounds the entire operation, including preconditions, by elapsed
time and total transactions. Defaults are 2000 ms and 500 transactions; allowed
ranges are 1-60000 ms and 1-10000 transactions. An in-flight response can extend
the wait by its configured timeout. Failure after the write leaves the bias
outcome unconfirmed; there is no retry or rollback. Stop, disconnect and
reconstruction do not remove bias.

## Read sensor settings and set proximity offsets

`sensorSettings()` reads left bias/filter state and both proximity offsets in
mm. The two reads are not atomic. The filter value is a mode identifier, not
a bandwidth in Hz; right bias/filter readback is unavailable. Filter writes
are not provided.

With the RG2-FT stopped, call `setProximityOffsets(left_mm, right_mm)` to set both
offsets. Values must be finite and in 0-3276.7 mm; they are rounded to 0.1 mm.
An unavailable proximity channel does not prevent setting its offset.

The operation writes once, then waits up to 2 seconds for matching readback,
plus any in-flight response timeout. Success confirms the current configuration,
not storage across a restart. It does not zero F/T or calibrate proximity.
On failure after a write, check `sensorSettings()` before deciding whether to
send another request. No write is retried or rolled back automatically.

A running `ParallelGripperSession` owns its connection. Use its queued settings
methods instead of opening another connection.
