# Getting started

After [installation](installation.md), check the connection by reading the
tool without moving it. Use the [2FG7 TCP example](#read-state-over-modbus-tcp) for a **2FG7**. For an RG2-FT,
use the [fingertip sensor example](api/rg2ft-gripper.md#read-the-sensors).
For a HEX, use the [force/torque example](api/hex-sensor.md#read-measurements).
Both sensor examples use a Compute Box over TCP, not direct RTU.

Use one connection owner. Do not run these examples while a ROS hardware process
controls the same gripper. Do not call direct gripper methods from multiple
threads at the same time. While a managed session is connected, use that session
for all communication with the gripper.

## Read state over Modbus TCP

Save this as `main.cpp`. The constructor checks that the connected model is
a 2FG7. The example reads state and diagnostics; it sends no motion commands.

```cpp
#include <onrobot_tool_api/two_finger_gripper.hpp>
#include <exception>
#include <iostream>

int main(int argc, char **argv) {
  if (argc != 2) {
    std::cerr << "Usage: read_gripper GRIPPER_IP\n";
    return 2;
  }
  try {
    onrobot::TwoFingerGripper gripper(
        onrobot::Model::TwoFG7, onrobot::tcp(argv[1]));
    const auto state = gripper.state();
    const auto diagnostics = gripper.diagnostics();
    std::cout << "Firmware: " << gripper.identity().firmware_revision << '\n';
    std::cout << "External aperture: " << state.external_width_mm << " mm\n";
    if (diagnostics.temperature_c.valid) {
      std::cout << "Temperature: " << diagnostics.temperature_c.value << " C\n";
    }
    if (diagnostics.force_n.valid) {
      std::cout << "Signed measured force: " << diagnostics.force_n.value << " N\n";
    }
  } catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
```

Use the `CMakeLists.txt` from [installation](installation.md). Before running the
example, put your computer on the Compute Box's subnet. The default IP is
`192.168.1.1`; substitute the configured address if it has changed. Modbus TCP
defaults to port 502. Use `onrobot::tcp(argv[1], port)` for another port.

Build and run:

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/read_gripper 192.168.1.1
```

Look for `Firmware:` and `External aperture:` followed by a width in mm.
The program prints `Temperature:` and `Signed measured force:` only when
those readings are valid. A missing line does not mean zero.

## Modbus RTU

Replace the TCP connection expression with a configuration for the actual
serial device:

```cpp
const auto connection = onrobot::rtu(
    "/dev/ttyUSB0",
    onrobot::ModbusBaudRate::B1000000,
    onrobot::ModbusSlaveId::Single,
    onrobot::Timeout{ 1000, 1000, 1000 });
```

Pass `connection` to the gripper constructor. RTU uses 8 data bits, even parity
and 1 stop bit (8E1), at 115200 or 1000000 bit/s. Match the device's baud rate; use
`B115200` for 115200 bit/s. The mounting-dependent slave addresses are
`Single` = 65, `Primary` = 66 and `Secondary` = 67. Your user must have
permission to access the serial device.

Only one Modbus master may use the serial bus.

## Choose the API

- [2FG7 and 2FG14](api/two-finger-grippers.md): `TwoFingerGripper`
- [RG2 and RG6](api/rg-grippers.md): `RgGripper`, with installation-specific limits
- [RG2-FT](api/rg2ft-gripper.md): `Rg2FtGripper` for conventional motion,
  fingertip readings and tilt; use a parallel session for managed realtime control
- [3FG15 and 3FG25 (evaluation only)](api/three-finger-grippers.md): `ThreeFingerGripper`
- [Parallel session](api/parallel-gripper-session.md): command timing, state,
  Stop and recovery for 2FG7, 2FG14, RG2, RG6 and RG2-FT
- For evaluation with vacuum tools, use [`VacuumGripper` for VG10/VGC10](api/vacuum-grippers.md)
  or [`Vgp20Gripper` for VGP20](api/vgp20-gripper.md).

The device classes use mm, mm/s, N, Nm and rad as indicated by their field names.
Three-finger commands use diameter, not parallel jaw aperture. Device limits
depend on the fitted fingers. See [supported devices](supported-devices.md)
before using realtime control and [diagnostics](diagnostics.md) before using
optional readings.
