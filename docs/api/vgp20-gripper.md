# VGP20 (evaluation only)

`Vgp20Gripper` controls four vacuum channels over Compute Box TCP. It is
separate from the two-channel VG10/VGC10 API. Direct RTU and realtime motion
control are not supported.

Use one caller and make one call at a time. Opening the connection reads
identity and state without changing settings or vacuum. A command returns
when the device acknowledges it, not when the tool has formed a seal or
vented the channel.

## Read state

```cpp
#include <onrobot_tool_api/vgp20_gripper.hpp>
#include <iostream>

int main()
{
    onrobot::Vgp20Gripper tool(onrobot::tcp("192.168.1.1"));
    const auto state = tool.state();
    std::cout << "Channel A: " << state.channels[0].vacuum_percent << "%\n"
              << "Supply fault: " << state.supply_fault << '\n';
}
```

Channels are ordered A, B, C, D. Each reports measured vacuum percentage and
the device's grip and release status. Electrical telemetry includes pump and
electronics current in amperes, supply voltages and temperature in degrees
Celsius. Pump speed is not available.

`received_at` is the host's steady-clock time when the response was processed.
It does not establish the device's sample age. Saved states do not update or
expire automatically. `state()` throws on communication failure or invalid
vacuum values; it never substitutes cached measurements. Device supply and
Quick Changer faults remain visible in the returned state.

## Grip and release

Check the device faults and keep the work area clear before gripping. The two
functions below are separate actions. The release function vents all four
channels. Call it only when every workpiece is independently supported.

```cpp
#include <onrobot_tool_api/vgp20_gripper.hpp>
#include <stdexcept>

void gripChannelA(onrobot::Vgp20Gripper &tool)
{
    const auto state = tool.state();
    if (state.supply_fault || state.quick_changer_fault)
        throw std::runtime_error("Resolve the reported VGP20 fault before gripping");
    tool.command(onrobot::Vgp20Channel::A,
                 {onrobot::Vgp20Mode::Grip, 20, true});
    // Read later state to check the device's reported grip result.
}

void releaseSupportedWorkpieces(onrobot::Vgp20Gripper &tool)
{
    const auto state = tool.state();
    if (state.supply_fault || state.quick_changer_fault)
        throw std::runtime_error("Resolve the reported VGP20 fault before this routine release");
    tool.release();
}
```

Use a whole percentage (5-60%) for Grip. `require_grip=true` marks the
channel as required for the device's grip operation. It is not a payload
retention guarantee. Release requires a zero target and `require_grip=false`.
There is no supported Idle command.

`command()` leaves the other three channel commands unchanged. `commandAll()`
validates four commands before sending them together. `release()` explicitly
vents all four. Read `state()` again to check release status and measured vacuum.
Set Grip or Release explicitly for every batch element. Omitted or default
commands are rejected before communication; they do not release a channel.

## Communication failure

A failed command acknowledgement means the command may still have reached the
device. The connection is closed and the SDK does not retry. Reconstruct the
object to reconnect, inspect state, then send a new explicit command.
Disconnect and destruction do not vent a potentially supported payload.
An application must plan for communication loss during both grip and release.
Response timeouts do not provide a hard realtime bound on the whole call.

Return to [supported devices](../supported-devices.md).
