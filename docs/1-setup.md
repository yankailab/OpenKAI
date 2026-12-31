# Setup and installation

OpenKAI needs a C++17 compiler, Git and CMake 3.18 or newer. Some modules
require a newer toolchain. Clone the repository into a writable directory
and keep network access available during the first configuration.

```bash
git clone --depth 1 https://github.com/yankailab/OpenKAI.git
cd OpenKAI
```

## Install prerequisites

On Ubuntu, Debian or Raspberry Pi OS, run the script as your normal user.
With no options it installs the base build tools and libraries.

```bash
./okApt.sh
```

For optional features, include the relevant [package groups](#optional-prerequisites)
in the same command. For example, to check and then install the prerequisites
for OpenCV and GLIM, run these commands from the repository root.

```bash
./okApt.sh --check --opencv --glim
./okApt.sh --opencv --glim
```

- `--check` reads the local package database without sudo or network access.
  It exits with status 0 when all selected packages are installed and 1 when
  any are missing. Check the required compiler and CMake versions separately.
- `--help` lists all groups. `--all` selects every group and can require a
  large download. For `WITH_ALL_MODULES`, use `--boost --opencv`.
- The script skips installed packages. If any are missing, it runs
  `sudo apt-get update` once, then `sudo apt-get install` for the missing
  packages. Root containers run apt directly. Review any dependency upgrades
  in apt's plan. Use `--yes` to accept the installation prompt automatically.
  The script disallows removals and never runs a system-wide upgrade.

The script targets the host architecture. For cross-compilation, provision
your target sysroot separately. See the [package lists](https://github.com/yankailab/OpenKAI/blob/master/okApt.sh)
if you manage dependencies manually. On Raspberry Pi OS, use
`sudo raspi-config` for board settings.

## Build OpenKAI

Run CMake as your normal user. It never calls `okApt.sh`. Select the
[build options](#build-options) independently of the package groups.

```bash
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release -DBUILD_EXECUTABLE=ON
cmake --build . --parallel 4
```

The default output is `libOpenKAI.so`. The example adds the `OpenKAI`
executable for launching JSON configurations. From the repository root,
run `./build/OpenKAI jsonCfg/<name>.json` with a configuration supported by
your enabled modules.

Pass additional options on the same `cmake ..` command. To add MAVLink and
serial I/O to an existing build, run these commands from `build/`.

```bash
cmake .. -DUSE_MAVLINK=ON -DWITH_PROTOCOL=ON -DWITH_IO=ON
cmake --build . --parallel 4
```

### How dependencies are built

CMake shallow-clones the required repositories with `--depth 1` into
`OpenKAI/3rdparty/` and prepares them **during configuration**. The first
`cmake ..` can take a long time for OpenCV, GLIM or MuJoCo. Each standalone
CMake project builds in Release mode under `3rdparty/build/<name>/`.
Most install into `3rdparty/install/`. Header-only libraries, directly
compiled sources and SDK binaries can be used straight from the checkout.
OpenKAI links against these local copies without a system install or SDK
directory flags.

- Set `-DOPENKAI_JOBS=2` to limit dependency builds on low-memory systems.
  The initial default is `CMAKE_BUILD_PARALLEL_LEVEL` from the environment
  or four jobs. The `--parallel` flag on the build command controls OpenKAI.
- Reconfiguration reuses the checkouts. Repositories without a pinned version
  use the default branch at the first checkout.
- All build directories in one checkout share `3rdparty/`. Use separate
  OpenKAI checkouts for incompatible toolchains or dependency configurations.
  To start fresh, move `3rdparty/` and the OpenKAI build directory aside
  and configure again. Preserve any local changes and keep the dependency
  tree available while using binaries linked to it.

## Build options

`WITH_*` selects OpenKAI modules and `USE_*` selects integrations. Add
`-D<option>=ON` to enable an option. The combinations below build the
corresponding modules. See the linked guides for extra packages.

| Options | Repository or feature |
| --- | --- |
| All builds | Eigen `5.0.1`. System glog is on by default. |
| `BUILD_EXECUTABLE` | Build the JSON application launcher. |
| `BUILD_SAMPLES` | Build the rover sample and enable its MAVLink, autopilot, ArduPilot, navigation, protocol, I/O and Universe dependencies. |
| `WITH_ALL_MODULES` | Enable the standard module groups and OpenCV with contrib. Select hardware SDKs separately. |
| `USE_MAVLINK` + `WITH_PROTOCOL` | MAVLink `c_library_v2` headers and the protocol module. Add `WITH_AUTOPILOT` and `WITH_ARDUPILOT` for flight controllers. |
| `USE_LIBMODBUS` | libmodbus for protocol, I/O, actuator or sensor modules. |
| `USE_FTSERVO` | [FTServo_Linux](FTServo.md), also enables actuators. |
| `USE_XARM` + `WITH_ACTUATOR`, `USE_DYNAMIXEL` | [xArm and Dynamixel SDKs](misc.md#xarm-and-dynamixel). |
| `USE_IMGUI` + `WITH_UI` + `WITH_UNIVERSE` | [Dear ImGui](3D/ImGuiViewer.md) with GLFW or SDL2. |
| `USE_OPENCV` + `WITH_VISION` | [OpenCV](opencv.md) `5.0.0`. `USE_OPENCV_CONTRIB` also enables OpenCV. Both contrib and CUDA builds use the matching extra modules. |
| `USE_OPEN3D` + `WITH_UNIVERSE` | [Open3D](Open3D.md) `v0.19.0`. |
| `USE_GLIM` + `WITH_SLAM` | [GTSAM](GLIM.md) `4.3a1`, gtsam_points and GLIM `v1.2.2`. |
| `USE_MUJOCO` | [MuJoCo](sim/MuJoCo.md) `4.1.0` with Filament and Vulkan. |
| `USE_REALSENSE`, `USE_ORBBEC` or `USE_SCEPTER_SDK` | librealsense `v2.58.4`, OrbbecSDK_v2 or ScepterSDK. Add `WITH_VISION` and `USE_OPENCV` for the RGB-D drivers. |
| `USE_XDYNAMICS` + `WITH_VISION` + `USE_OPENCV` | CMake selects the Linux x86-64 or ARM64 XDynamics SDK `V3.4.3.8` from [OpenKAI_exm](https://github.com/yankailab/OpenKAI_exm). |
| `USE_SPOR_SENSOR_SDK` + `WITH_SENSOR` | [SporSensorSdk](https://github.com/yankailab/SporSensorSdk) for the laser line scanner. |
| `USE_JETSON_INFERENCE` | [Jetson Inference and jetson-utils](misc.md#jetson-inference). |
| `USE_GPHOTO2` | libgphoto2 `libgphoto2-2_5_31-release` and the `gphoto2-2_5_28-release` CLI. |
| `USE_M4RI` | M4RI, including its upstream checks. |
| `WITH_IO` + `USE_WSSERVER` | WebSocket I/O uses system Boost.Asio and Beast. |

GPU drivers, toolkits and standalone binary downloads remain separate.
See [YOLO26](YOLO26DetectONNX.md) for the ONNX Runtime `1.26.0` binary release
used with `USE_ONNXRUNTIME`, `USE_OPENCV` and `WITH_DETECTOR`.

## Optional prerequisites

Combine as many groups as needed in one `./okApt.sh` invocation. Every
selection includes the base packages. For example, a GLIM build with a
RealSense camera uses `./okApt.sh --glim --opencv --realsense`.

| Package group | When to use it |
| --- | --- |
| `--boost` | Boost 1.70 or newer for `WITH_NET`, `WITH_UNIVERSE`, samples or WebSocket I/O |
| `--modbus`, `--m4ri` | Autotools for `USE_LIBMODBUS` or `USE_M4RI` |
| `--opencv` | [OpenCV](opencv.md) with or without contrib. Includes video I/O on all hosts and desktop packages on non-ARM hosts. |
| `--video`, `--desktop` | Video I/O and codecs, or GTK and desktop video sinks, independently of OpenCV |
| `--glim` | [GLIM](GLIM.md) CPU SLAM, including Boost |
| `--open3d` | [Open3D](Open3D.md), including Boost and the ARM headless packages on ARM |
| `--pcl` | System Point Cloud Library for `USE_PCL` |
| `--imgui`, `--imgui-sdl2` | [ImGui](3D/ImGuiViewer.md) with GLFW and OpenGL, or SDL2 and OpenGL ES. Both include Boost. |
| `--mujoco` | [MuJoCo](sim/MuJoCo.md) with Filament and Vulkan |
| `--gphoto2`, `--realsense` | Build prerequisites for the corresponding camera repositories |
| `--exif` | ExifTool for JPEG metadata editing |
| `--opencl` | OpenCL headers, loader and `clinfo` |
| `--onnxruntime` | Download and extraction tools for the [ONNX Runtime archive](YOLO26DetectONNX.md) |
| `--jetson-inference` | [Jetson Inference](misc.md#jetson-inference) system libraries. Supply JetPack, CUDA, cuDNN and TensorRT separately. |

### OpenCL

After `./okApt.sh --opencl`, install a runtime for your GPU, such as the
[Intel compute runtime](https://github.com/intel/compute-runtime/releases),
and check available devices with `clinfo`.

### CUDA toolkit

```bash
wget https://developer.download.nvidia.com/compute/cuda/13.4.2/local_installers/cuda_13.4.2_linux.run
sudo sh cuda_13.4.2_linux.run

echo 'export PATH=/usr/local/cuda-13.4/bin:$PATH' >> ~/.bashrc
echo 'export LD_LIBRARY_PATH=/usr/local/cuda-13.4/lib64:$LD_LIBRARY_PATH' >> ~/.bashrc
source ~/.bashrc
```

### Modbus

Use `bUse0x41=false` for `w_LeddarVu` with upstream libmodbus. The optional
`0x41` mode needs a custom response-length patch.

### gPhoto2

After configuring with `USE_GPHOTO2`, run
`./3rdparty/install/bin/gphoto2 --version` from the repository root.

### RealSense

The local build uses the RSUSB backend and skips standalone tools and
examples. Enable `USE_CUDA` for a CUDA build on Jetson.

## Device access

Compiling the software does not change system USB permissions. If needed,
install the udev rules for your connected camera **after** configuring,
from the repository root.

```bash
# RealSense
(cd 3rdparty/librealsense && sudo bash scripts/setup_udev_rules.sh)

# Orbbec
(cd 3rdparty/OrbbecSDK_v2/scripts/env_setup && sudo bash install_udev_rules.sh)
sudo udevadm control --reload-rules
sudo udevadm trigger
```

For gPhoto2, the local `print-camera-list` tool can generate device rules.
On systems with udev 201 or newer, run these commands from the repository root.

```bash
tool=./3rdparty/install/lib/libgphoto2/print-camera-list
"$tool" udev-rules version 201 group plugdev mode 0660 | sudo tee /etc/udev/rules.d/90-libgphoto2.rules >/dev/null
"$tool" hwdb | sudo tee /etc/udev/hwdb.d/20-gphoto.hwdb >/dev/null
```

For Scepter direct connections, use host address `192.168.1.100` and netmask
`255.255.255.0`. The SDK loads from the checkout without editing `ld.so.conf`.

### Livox

The native `w_Livox1` (Avia generation) and `w_Livox2` (Mid-360 generation)
drivers implement the Ethernet protocols directly. They need no Livox SDK.
Enable `WITH_SENSOR` and `WITH_UNIVERSE` when building. Use
`jsonCfg/Livox1.json` or `jsonCfg/Livox2.json`, and set `Lvx1.lvxIP` to the
sensor's address. Configure the host Ethernet interface on the same subnet.
`lvxHostIP: "0.0.0.0"` selects the host interface from the route to the sensor.

See the [Livox1 viewer setup](https://github.com/yankailab/OpenKAI/blob/master/html/viewer/w_Livox1/README.md) or
[Livox2 viewer setup](https://github.com/yankailab/OpenKAI/blob/master/html/viewer/w_Livox2/README.md) for UDP ports,
build options, and sensor controls.

## Samples and applications

Add `-DBUILD_SAMPLES=ON` to build the programs under `samples/<name>/`.
CMake discovers each sample's `CMakeLists.txt` and writes executables under
`build/samples/<name>/`. For example, a sample with a `main.cpp` needs

```cmake
add_executable(MySample main.cpp)
target_link_libraries(MySample PRIVATE OpenKAI::OpenKAI)
```

### Use installed OpenKAI in another project

Installation of OpenKAI itself is optional. From the repository root, after
building, install it under a prefix you own.

```bash
cmake --install build --prefix "$HOME/.local"
```

Then use the installed package in the application's `CMakeLists.txt`.

```cmake
cmake_minimum_required(VERSION 3.18)
project(MyApp LANGUAGES CXX)
find_package(OpenKAI CONFIG REQUIRED)
add_executable(MyApp main.cpp)
target_link_libraries(MyApp PRIVATE OpenKAI::OpenKAI)
```

The target provides C++17, the feature definitions, header paths and link
dependencies. Include headers such as `<OpenKAI/Instance/InstanceMgr.h>`.
Keep the original `3rdparty/` directory in place. The installed package and
runtime search paths reference it. To use a custom OpenKAI prefix, pass
`-DCMAKE_PREFIX_PATH="$HOME/.local"` when configuring the application.
