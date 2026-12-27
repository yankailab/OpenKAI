# Open3D

Enable Open3D for point-cloud processing and registration in `WITH_UNIVERSE`.
The [browser viewer](3D/WebViewer3D.md) and [ImGui viewer](3D/ImGUIviewer.md)
can run without it.

## Prerequisites

Use CMake 3.24 or newer. Install the [OpenKAI prerequisites](1-setup.md),
including Boost for `WITH_UNIVERSE`, then install the Open3D build packages.

```bash
sudo apt-get -y install libjsoncpp-dev libc++1 gfortran libfmt-dev
sudo apt-get -y install xorg-dev libglu1-mesa-dev libxcb-shm0
sudo apt-get -y install python3 python3-pip
sudo apt-get -y install libc++-dev libc++abi-dev ninja-build
```

On ARM, including Raspberry Pi, install the headless rendering packages too.

```bash
sudo apt-get -y install libglew-dev libglfw3-dev libosmesa6-dev libxkbcommon-dev
```

The default desktop build uses prebuilt Filament. For a custom Open3D build
that compiles Filament from source, the additional packages are

```bash
sudo apt-get -y install clang libsdl2-dev libxi-dev
```

## Build with Open3D

Run from the OpenKAI repository root.

```bash
mkdir -p build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release -DWITH_UNIVERSE=ON -DUSE_OPEN3D=ON
cmake --build . --parallel 4
```

CMake clones Open3D `v0.19.0` into `3rdparty/Open3D`, builds a shared
Release library with OpenKAI's local Eigen 5 and links it from
`3rdparty/install`. Keep the network connected while Open3D retrieves its
own dependencies.

The desktop build enables the GUI, WebRTC and SIMD. On ARM, CMake selects
headless OSMesa rendering, applies the bundled GLEW compatibility patch and
disables the GUI, WebRTC, SIMD and IPP. Both profiles omit Open3D's examples,
tests, Python bindings, TensorFlow operators and CUDA module. See
`cmake/OpenKAIOpen3D.cmake` for the full settings.
