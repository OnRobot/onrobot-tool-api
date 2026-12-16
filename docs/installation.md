# Installation

Use Ubuntu 24.04 on amd64 (x86_64). To build a C++ application, use the
runtime and development packages from the **same build**. If you already have
the pair, use those files. For a published SDK, download both from the same
[GitHub Release](https://github.com/OnRobot/onrobot-tool-api/releases/latest).

| Package | Contents |
|---|---|
| `libonrobot-tool-api1_<version>_amd64.deb` | Shared library required at runtime |
| `libonrobot-tool-api-dev_<version>_amd64.deb` | Public headers, guides, examples and CMake integration |

Check that both filenames have the same complete Debian version in place of
`<version>`. On an offline system, make the dependencies available first.
Run this command from a directory containing **only one matching pair**:

```bash
sudo apt install \
  ./libonrobot-tool-api1_*_amd64.deb \
  ./libonrobot-tool-api-dev_*_amd64.deb
```

The runtime depends on `libmodbus5`. You do not need the Tool API source or
`libmodbus-dev` to build your application.

The installed documentation starts at
`/usr/share/doc/onrobot_tool_api/README.md` and matches the GitHub guides for
that SDK release.

## Use from CMake

Use CMake 3.21 or newer and a C++17 compiler. Save this `CMakeLists.txt` next
to the `main.cpp` from the [read-only 2FG7 example](getting-started.md#read-state-over-modbus-tcp):

```cmake
cmake_minimum_required(VERSION 3.21)
project(read_gripper LANGUAGES CXX)

find_package(onrobot_tool_api REQUIRED CONFIG)

add_executable(read_gripper main.cpp)
target_link_libraries(read_gripper PRIVATE onrobot::tool_api)
```

The example shows the build command and what a successful read prints.

## Header/runtime mismatch

Old workspace libraries selected through `LD_LIBRARY_PATH` can override the
installed runtime. If CMake reports a header/runtime mismatch, remove the
stale library overlay from the shell environment and configure a clean build
directory. Do not combine headers and libraries from different SDK releases.
