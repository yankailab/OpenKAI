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

## Dependencies
Install the [system packages](./docs/1-setup.md#install-prerequisites) first.
CMake fetches Eigen 5.0.1 and the repositories for your selected options into
`3rdparty/`, builds them locally and links OpenKAI against them.

```sh
git clone --depth 1 https://github.com/yankailab/OpenKAI.git
cd OpenKAI
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release -DBUILD_EXECUTABLE=ON
cmake --build . --parallel 4
```

See [build options](./docs/1-setup.md#build-options) for optional SDKs and modules.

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
