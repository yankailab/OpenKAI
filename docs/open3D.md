# Open3D

Enable Open3D for point-cloud processing and registration in `WITH_UNIVERSE`.
The [browser viewer](3D/WebViewer3D.md) and [ImGui viewer](3D/ImGUIviewer.md)
can run without it.

## Prerequisites

Use CMake 3.24 or newer. Run the [package installer](1-setup.md) from the
repository root. It includes Boost for `WITH_UNIVERSE` and selects headless
rendering packages on ARM, including Raspberry Pi.

```bash
./okApt.sh --open3d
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
