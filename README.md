<p align="center">
<img src="https://github.com/yankailab/OpenKAI/raw/master/data/OK.png" width=300px alt="OpenKAI">
</p>

# OpenKAI: A lightweight & paralleled framework for unmanned vehicle and robot control
OpenKAI is an open-source framework that realize rapid prototyping & development of unmanned vehicles and robots.
It features a simple and unified multi-threading modular architecture which is purely written in C++.
OpenKAI is light weight to run on embedded hardwares yet is scalable to utilize the resources on high performance platforms.
OpenKAI is highly customizable for versatile applications and easily expanded to support new devices.

We are keep adding supports for sensors and actuators available on market from hackable modules to industry solutions.
The supported devices can be used easily as an abstracted object in OpenKAI.
We welcome contributions from vendors to provide evaluation device, as well as coders from open-source community.

## Platforms
Tested but not limited to
* x86 PC (>= Ubuntu 20.04 LTS, recommended 24.04 LTS)
* NVIDIA Jetson series (JetPack/Ubuntu)
* Raspberry Pi (Raspberry Pi OS)
* Kakip (Under testing)

## Build OpenKAI

On Ubuntu, Debian or Raspberry Pi OS, run [okApt.sh](./okApt.sh) to install
system prerequisites. CMake fetches Eigen and the repositories for your
selected build options into `3rdparty/` and builds them locally.

```sh
git clone --depth 1 https://github.com/yankailab/OpenKAI.git
cd OpenKAI
./okApt.sh
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release -DBUILD_EXECUTABLE=ON
cmake --build . --parallel 4
```

For optional features, add package groups to the install command, for example
`./okApt.sh --opencv --glim`. Use `--check` to list missing packages without
sudo and `--help` to see all groups. Select the corresponding
[build options](./docs/1-setup.md#build-options) separately in CMake.

## Updating clients and launch files

Rerun CMake and rebuild OpenKAI, then rebuild C++ clients and plugins with the
matching headers and library. Use the
[ver.2 class names](./docs/OpenKAI_CPP_Coding_Standard.md#class-names) in source
code and launch files. Update configuration keys in included files and command
payloads too. Keep instance names and link values unchanged.

In [the Orbbec example](./jsonCfg/GLIM_orbbec.json), `w_Orbbec` writes to two
`d_RGBFrame` instances. The `d_RGBFrameOut` key points to `OrbbecRGB` and
`d_RGBFrameDepthOut` points to `OrbbecDepth`.

The updated [editor catalog](./html/console/editor/SCHEMA.md) lists 129
creatable classes, up from 127. The two additions, `w_AFM711` and
`d_RadarObjStream`, were already registered under their former names. Enable
`WITH_SENSOR` when building OpenKAI to use `w_AFM711`.

## Interfaces
* UART
* USB
* CAN (incl. USB <-> CAN converter)
* RS-485 (USB <-> RS-485 converter)
* Ethernet

## Protocols
* Mavlink 2
* Modbus
* TCP/UDP
* WebSocket
* JSON

## External controllers
* Mavlink compatible flight controllers
* Oriental Motor (Modbus/RS-485)
* ZLAC 8015 (Modbus/RS-485)

## Sensors
* Intel Realsense.
* Orbbec
* Livox
* LeddarTech LeddarVu
* TOFsense
* Raspberry Camera module

## Actuators
* Oriental Motor
* DRV8825

## Setup and documentation
Read the [OpenKAI Guide](https://docs.openkai.tech) or the
[setup and installation source](./docs/1-setup.md).

The documentation site is generated from the Markdown files in `docs/` with
VitePress and published by GitHub Actions. See
[contributing to the documentation](./docs/contribute/docs.md) for local preview
and editing instructions.
