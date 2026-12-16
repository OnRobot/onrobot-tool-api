<p align="left">
  <img src="docs/images/onrobot-logo.png" alt="OnRobot" width="260">
</p>

# OnRobot Tool API

Connect a C++17 application to an OnRobot tool over its supported Modbus TCP or
RTU connection. ROS is not required. The SDK provides a shared library, public headers
and CMake integration for Ubuntu 24.04 on amd64 (x86_64).

**Supported grippers:** 2FG7, 2FG14, RG2, RG6 and RG2-FT.
See [supported devices](docs/supported-devices.md) for control modes and
connection requirements.

The 3FG API is available for evaluation only (3FG15 and 3FG25). The vacuum
grippers (VG10, VGC10 and VGP20) and the HEX force/torque sensor are also
for evaluation only.

## Get started

1. [Install the matching runtime and development packages](docs/installation.md).
2. [Read the state of a 2FG7](docs/getting-started.md), or start with the
   [read-only RG2-FT sensor example](docs/api/rg2ft-gripper.md#read-the-sensors).
3. Before sending a motion command, secure the gripper, clear its workspace
   and provide an independent means of stopping the equipment.

| Guide | Contents |
|---|---|
| [Getting started](docs/getting-started.md) | Build a read-only example; TCP and RTU setup |
| [Installation](docs/installation.md) | Debian packages and CMake integration |
| [Supported devices](docs/supported-devices.md) | Models, firmware compatibility and control modes |
| [2FG7 and 2FG14](docs/api/two-finger-grippers.md) | Widths, commands, signed force and supply power |
| [RG2 and RG6](docs/api/rg-grippers.md) | Fingertip aperture, angular velocity and safety state |
| [RG2-FT](docs/api/rg2ft-gripper.md) | Read fingertip sensors and tilt; control position, angular velocity and closing force after contact |
| [3FG15 and 3FG25](docs/api/three-finger-grippers.md) | Evaluation support for diameter and angle commands |
| [VG10 and VGC10](docs/api/vacuum-grippers.md) | Evaluation: grip, idle or vent two vacuum channels |
| [VGP20](docs/api/vgp20-gripper.md) | Evaluation: grip or vent four vacuum channels |
| [HEX sensor](docs/api/hex-sensor.md) | Evaluation force/torque readings and explicit zeroing |
| [Parallel session](docs/api/parallel-gripper-session.md) | Managed loop, watchdog, Stop and recovery |
| [Diagnostics](docs/diagnostics.md) | Available readings, where they come from and how to use them |
| [Changelog](CHANGELOG.md) | Changes and compatibility notes |

## Offline documentation

The development package installs these same guides under
`/usr/share/doc/onrobot_tool_api/`. Start with `README.md`; relative links and
images use the same layout as the GitHub documentation.

## Safety

Software Stop and communication watchdogs are not safety-rated emergency stops.
Support the workpiece before releasing it. Check grip force and payload
retention with the fingers and workpiece you intend to use.

## License

The distributed library, public headers and documentation use the
[BSD 3-Clause License](LICENSE). Third-party components retain their respective
licenses. The SDK implementation source is not part of the distribution.
