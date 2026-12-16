# VG10 and VGC10 vacuum control

Use `VacuumGripper` to control the two VG10 or VGC10 vacuum channels
(evaluation only). Opening the connection reads product and firmware identity.
It does not change vacuum or settings. Use one caller and make one call at a time.

| Operation | Effect |
|---|---|
| Grip | Regulate the selected channel to a whole percentage from 0-80%. |
| Idle | Stop pumping on the selected channel without venting it. |
| Release | Vent the selected channel. Support the workpiece first. |

`command()` changes one channel. `commandBoth()` validates both requests before
sending them together. Idle and Release require a zero target. A zero Grip
target is still a Grip command; use Release to vent.

```cpp
#include <onrobot_tool_api/vacuum_gripper.hpp>
#include <iostream>

int main()
{
    onrobot::VacuumGripper gripper(onrobot::Model::VG10,
                                   onrobot::tcp("192.168.1.1"));
    const auto state = gripper.state();
    // Channels A and B, in percent of atmospheric pressure:
    std::cout << state.vacuum_percent[0] << "%, " << state.vacuum_percent[1] << "%\n";
}
```

Support the workpiece before using either function below. The first requests
20% vacuum on both channels. Check subsequent readings before moving a
workpiece. Call the second function only when it is safe to vent both channels.

```cpp
#include <onrobot_tool_api/vacuum_gripper.hpp>

void gripBoth(onrobot::VacuumGripper &gripper)
{
    using namespace onrobot;
    gripper.commandBoth({VacuumCommand{VacuumMode::Grip, 20},
                         VacuumCommand{VacuumMode::Grip, 20}});
}

void releaseSupportedWorkpiece(onrobot::VacuumGripper &gripper)
{
    gripper.release();
}
```

Feedback includes measured vacuum percentage for each channel, supply voltage,
current, temperature and pump speed. It does not report a confirmed seal or
payload retention. A successful command only confirms device acknowledgement.
The device interface has no acquisition counter, so a successful read does not
establish the age of the Compute Box's underlying sensor sample.

Calls use the connection's configured timeouts. A failed command may have
reached the device. Communication failure closes the connection. Reconstruct
the object to check identity and read state before deciding on another command.
The SDK does not replay the failed request. Disconnecting or destroying the
object does not vent the channels. Support the workpiece before requesting Release.

VG10 and VGC10 channel control have been checked over Compute Box TCP.
Direct RTU still requires physical verification. Neither model has
parallel-gripper realtime position, velocity or force control.
