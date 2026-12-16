# HEX force/torque sensor

`onrobot::HexSensor` reads three force components in N and three torque
components in Nm through Compute Box Modbus TCP. This API is available for
evaluation. It does not provide gripper control or direct RTU support.

The connection verifies the HEX family, not the E/H variant. You can record a
known variant with `HexOptions::variant`; it does not change scaling or verify
the physical product. `firmwareRevision()` returns the reported numeric revision.
The TCP transport checks transaction IDs, but does not check the device address
echoed in replies. Connect only to a trusted Compute Box.

## Read measurements

Use one caller and make one call at a time. Opening the connection and reading
state do not change the sensor settings. Close other applications that could
change those settings.

```cpp
#include <onrobot_tool_api/hex_sensor.hpp>

void read(onrobot::HexSensor &sensor) {
    auto state = sensor.state();
    if (state.usable()) {
        // Use state.force_n and state.torque_nm here, in device axes.
    }
}
```

The first response establishes a sample-counter baseline and is not usable.
Poll again to observe an advancing sample. The
[read-only example](../../examples/hex_read_sensor/main.cpp) prints 20 responses
without zeroing the sensor or changing settings. After [installing the SDK](../installation.md),
run these commands from a writable directory. Use your Compute Box address
and port in the last command:

```bash
cmake -S /usr/share/doc/onrobot_tool_api/examples/hex_read_sensor -B hex-example-build
cmake --build hex-example-build --parallel 2
./hex-example-build/onrobot_hex_read_sensor 192.168.1.1 502
```

The program succeeds if it receives at least one usable response. This checks
communication and sample progress, not force accuracy or a sustained data rate.

## Freshness and status

`usable()` requires healthy device status, no unresolved bias request and a recent
accepted forward update. It also checks elapsed time when called, so an old
saved response becomes unusable. The default freshness timeout is 100 ms;
`HexOptions::freshness_timeout` accepts 1-1000 ms.
Each response is a copy. Do not use a previous reading after zeroing, removing
zero or disconnecting. Read state again before using it for control.

Repeated counter values do not refresh the update time. A decrease (including
rollover), a forward jump of 32768 or more, or a long gap starts a new baseline.
Wait for the next healthy forward update. The counter alone cannot distinguish
every restart from normal progress. Check `progress` for the type of update.
After a status fault, the next healthy forward update can be usable.

Status errors, overload warnings, calibration warnings and unknown status make
the response unusable. The returned values remain available for diagnostics.
Healthy status is not a load-capacity or accuracy check. Apply the product's
loading limits separately.

Host receipt and update times do not give sensor acquisition age. A response
does not guarantee that all components were captured at the same instant.
Component signs and axes are preserved; the SDK does not transform the wrench
to a robot or tool frame.

Communication failure throws `DeviceError` and closes the connection.
Call `reconnect()` on the same object to recheck the device and settings without
clearing an uncertain bias result. No command is automatically replayed. If you
replace the object, copy `requiresBiasConfirmation()` into the new object's
`HexOptions::require_bias_confirmation`. Retain that flag in your application
when restarting it after an uncertain request.
For recovery after a process exit, save a pending flag for that sensor before
calling zero/unzero. Clear it only after the call passes its checks. Restore
`require_bias_confirmation=true` when that flag remains set. The SDK does not
persist application state.

## Zero and remove zero

Keep the sensor unloaded and stationary throughout either operation. Zeroing
requests a new zero offset; it does not calibrate force accuracy. These calls
are explicit and blocking:

```cpp
#include <onrobot_tool_api/hex_sensor.hpp>

onrobot::HexState zero(onrobot::HexSensor &sensor) {
    return sensor.zeroForceTorque();
}

onrobot::HexState removeZero(onrobot::HexSensor &sensor) {
    return sensor.unzeroForceTorque();
}
```

Each call first checks healthy advancing feedback, then sends one request.
Zeroing checks bias readback and ten distinct later forward observations.
Removing zero checks readback and one later forward observation. A decreasing
counter restarts the observation count. Returned values are actual readings,
not values forced to zero by the SDK.
If the time between forward updates reaches the freshness timeout, confirmation
starts counting again. This applies even if no poll observed the stale interval.

A successful call means those readback and progress checks passed. The interface
does not provide request-specific completion evidence. In particular, repeating
zero while bias is already enabled cannot prove that this request changed the
offset. `bias_confirmed` reports the SDK checks, not offset accuracy. With no
request made by this object, the SDK assumes the existing bias is acceptable
unless `require_bias_confirmation` was set.

`HexBiasWait` defaults to 2 seconds and 500 total transactions, including
preflight. Supported bounds are 1-60000 ms and 1-10000 transactions. One in-flight
response timeout can exceed the wait; it is not a hard realtime deadline.
The best-case total is 25 transactions for zero or 7 for unzero. The SDK will
not write when the remaining budget cannot cover those confirmation reads or
when its own required polling delays cannot fit within the remaining timeout.
Short freshness limits also require fast enough sample updates, communication
and scheduling.

If confirmation fails after the request, bias is uncertain. Subsequent readings
from that object remain unusable until an explicit zero/unzero operation
satisfies its checks. The SDK does not retry the write or roll it back. Reconnecting cannot
establish whether a previous zero operation completed correctly. Check the
physical conditions before explicitly retrying.

## Settings

`settings()` reads bias state, filter selection and the reported cycle time.
A zero cycle setting means unknown; other values are retained as reported.
Filter modes are 0 (disabled), 1-6 (nominal 500, 150, 50, 15, 5 and 1.5 Hz),
and 7 (the device's special filter). These names do not establish measured
bandwidth. This API does not change filters, acquisition rate or persistent
calibration. Sensor autocalibration is not available through this interface.

Return to [supported devices](../supported-devices.md).
