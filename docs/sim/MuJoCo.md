# MuJoCo with Filament on Ubuntu 26.04

Use the [MuJoCo 4.1.0 Linux release](https://github.com/google-deepmind/mujoco/releases/tag/4.1.0)
for Ubuntu 26.04 LTS on x86-64. It includes MuJoCo Studio and a command-line
renderer. Both use [Filament](https://mujoco.readthedocs.io/en/stable/programming/rendering.html#filament-rendering)
for physically based rendering.

For **OpenKAI embedding**, install the prerequisites and go directly to
[Build MuJoCo with Filament](#build-mujoco-with-filament). The source checkout
is `$HOME/dev/mujoco`, alongside `$HOME/dev/OpenKAI`. The prebuilt archive is
optional and useful for trying Studio or rendering a PNG.

## Install prerequisites

Run the commands in a desktop terminal. The x86-64 binaries require an AVX-capable
CPU. Enable the Ubuntu Universe repository if APT cannot find `mesa-utils`.

```bash
sudo apt-get update
sudo apt-get install -y ca-certificates curl file libgl1 libglx0 libx11-6 mesa-utils \
    libvulkan1 vulkan-tools
```

The same MuJoCo binaries and CMake options work with or without the CUDA Toolkit.
MuJoCo runs the physics on the CPU. Filament uses the graphics driver through
OpenGL or Vulkan. OpenKAI's `USE_CUDA` option is independent of this setup.
Follow the section for your graphics driver, then check OpenGL.

### Intel or AMD without CUDA

Install the Ubuntu Mesa OpenGL drivers.

```bash
sudo apt-get install -y libgl1-mesa-dri libglx-mesa0 mesa-vulkan-drivers
```

### NVIDIA with or without CUDA

If the NVIDIA desktop driver is already working, keep it. Otherwise, select the
recommended [NVIDIA driver](https://ubuntu.com/server/docs/how-to/graphics/install-nvidia-drivers/)
in **Software & Updates → Additional Drivers** and
restart Ubuntu. Check that the driver can see the GPU.

```bash
nvidia-smi
VK_DRIVER_FILES=/usr/share/vulkan/icd.d/nvidia_icd.json vulkaninfo --summary
```

Check that `deviceName` identifies the NVIDIA GPU. The commands below use
Ubuntu's NVIDIA Vulkan driver manifest for the current command only. If the
driver uses a different filename, use the corresponding path from
`/usr/share/vulkan/icd.d/`. On Intel or AMD, omit `VK_DRIVER_FILES`.

### Check the graphics driver

```bash
echo "Session=$XDG_SESSION_TYPE DISPLAY=$DISPLAY"
glxinfo -B
```

Check the **OpenGL renderer string** for the expected GPU and the **OpenGL core
profile version** for 4.1 or newer. `llvmpipe` means Mesa is rendering on the CPU.
The Linux PNG example uses [OpenGL through GLX](https://github.com/google/filament/blob/1c5c51c2e40759235a9c0adc0b435d5273830773/filament/backend/src/opengl/platforms/PlatformGLX.cpp)
and needs a working X display even though it opens no window. On Wayland, use
XWayland (`sudo apt-get install xwayland`) if it is missing, then log in again.

## (Optional) Install the prebuilt binaries

Download the archive and its checksum into the same directory. Extract it only
after `sha256sum` reports `OK`.

```bash
mkdir -p "$HOME/dev"
cd "$HOME/dev"
version=4.1.0
archive="mujoco-${version}-linux-x86_64.tar.gz"
url="https://github.com/google-deepmind/mujoco/releases/download/${version}"

curl -fLO "$url/$archive" &&
curl -fLO "$url/$archive.sha256" &&
sha256sum -c "$archive.sha256" &&
tar -xzf "$archive"
```

Keep `bin/assets/`, `lib/` and `model/` in the extracted directory. The programs
locate the shared library and Filament assets relative to the executables.
No system-wide installation, Python package or separate Filament SDK is required.

## Test the prebuilt applications

### Render the car to a PNG

```bash
cd "$HOME/dev/mujoco-4.1.0"
./bin/render model/car/car.xml car.png --backend=filament \
    --width=1280 --height=720 --distance=0.65 --lookat=0,0,0.03 &&
file car.png
```

Open `$HOME/dev/mujoco-4.1.0/car.png`. The 1280 × 720 image should show the car
on a checkered floor. The [Filament render sample](https://github.com/google-deepmind/mujoco/blob/4.1.0/sample/render.cc)
uses OpenGL, so `FEngine resolved backend: OpenGL` is expected.

To compare with [Mesa software rendering](https://docs.mesa3d.org/envvars.html#envvar-LIBGL_ALWAYS_SOFTWARE)
on the CPU, run this optional check from the same directory with a working display.

```bash
LIBGL_ALWAYS_SOFTWARE=true ./bin/render model/car/car.xml car-cpu.png \
    --backend=filament --width=1280 --height=720 --distance=0.65 --lookat=0,0,0.03
```

### Run MuJoCo Studio

```bash
cd "$HOME/dev/mujoco-4.1.0"
./bin/mujoco_studio model/car/car.xml
```

Use `mujoco_studio` for Filament. The separate `simulate` viewer uses the classic
renderer. Press **Space** to resume if paused. Open **View → Inspector**, expand
**Controls** and move the `forward` and `turn` sliders to drive the car.

On Wayland, [Studio](https://mujoco.readthedocs.io/en/stable/studio/native_viewers.html#rendering-backends)
defaults to `opengl_headless` and displays the result in its window. For
Vulkan, use the [XWayland launch settings](#use-vulkan-on-a-wayland-desktop) below.

## Build MuJoCo with Filament

The Linux archive contains `libmujoco.so` and the Filament-enabled applications.
The native `mjrf_` rendering API lives in a [separate static library](https://github.com/google-deepmind/mujoco/blob/4.1.0/src/render/filament/CMakeLists.txt).
Build the matching MuJoCo tag to make this library and its dependencies available.

### Install build dependencies

MuJoCo uses C++20. These commands use Ubuntu 26.04's GCC 15 toolchain.
The [Filament shader tools](https://github.com/google/filament/blob/1c5c51c2e40759235a9c0adc0b435d5273830773/third_party/spirv-tools/CMakeLists.txt)
use Python 3 at build time. The native simulator needs no Python runtime.

```bash
sudo apt-get install -y build-essential cmake git pkg-config python3 \
    libgl1-mesa-dev libglu1-mesa-dev libegl-dev libvulkan-dev \
    libx11-dev libxcb1-dev libxcomposite-dev libxcursor-dev libxi-dev libxinerama-dev \
    libxrandr-dev libxxf86vm-dev libwayland-dev libxkbcommon-dev
```

### Configure and build

Use a separate source directory. CMake downloads the Filament revision selected
by MuJoCo and the other dependencies, so keep the network connected during
configuration. Enable the examples to build `render` alongside Studio.

```bash
mkdir -p "$HOME/dev"
cd "$HOME/dev"
git clone --depth 1 --branch 4.1.0 https://github.com/google-deepmind/mujoco.git mujoco
```

Run the following commands after the clone completes. With GCC 15,
`-Wno-error=pedantic` keeps the anonymous-struct diagnostics from Filament's
math headers as warnings when compiling MuJoCo's `render` sample.

```bash
cd "$HOME/dev/mujoco"
mkdir -p build
cd build

cmake ../ -G "Unix Makefiles" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_COMPILER=/usr/bin/gcc \
    -DCMAKE_CXX_COMPILER=/usr/bin/g++ \
    -DCMAKE_CXX_FLAGS="-Wno-error=deprecated-declarations -Wno-error=pedantic" \
    -DCMAKE_EXE_LINKER_FLAGS=-Wl,--no-as-needed \
    -DCMAKE_INTERPROCEDURAL_OPTIMIZATION=OFF \
    -DUSE_STATIC_LIBCXX=OFF \
    -DMUJOCO_USE_FILAMENT=ON \
    -DMUJOCO_BUILD_STUDIO=ON \
    -DMUJOCO_BUILD_EXAMPLES=ON \
    -DMUJOCO_BUILD_SIMULATE=OFF \
    -DMUJOCO_BUILD_TESTS=OFF \
    -DMUJOCO_TEST_PYTHON_UTIL=OFF \
    -DFILAMENT_SUPPORTS_VULKAN=ON \
    -DFILAMENT_SUPPORTS_WAYLAND=OFF \
    -DFILAMENT_BUILD_TESTING=OFF &&
make all -j$(nproc)
```

Filament compilation can use a lot of RAM. On a 32 GB machine with 32 logical
CPUs, use `make all -j14` to limit peak memory. If the compiler runs out of
memory, resume with `make all -j4` in the same directory.

### Check the source build

```bash
cd "$HOME/dev/mujoco/build"
ls lib/libmujoco.so lib/libmujoco_filament.a lib/libbluevk.a \
    bin/assets/ibl.ktx bin/assets/pbr.filamat bin/mujoco_studio bin/render
```

Keep the source and build directories. The [C++ sample](https://github.com/google-deepmind/mujoco/blob/4.1.0/sample/CMakeLists.txt)
links `mujoco::mujoco` and `mujoco::filament` in the same CMake build and copies
the compiled materials and lighting data to `bin/assets/`. MuJoCo 4.1.0's
installed CMake package exports the core library only. A separate project using
`find_package(mujoco)` alone will lack the `mujoco::filament` target.

### Use Vulkan on a Wayland desktop

Stay in the Wayland session. [Studio 4.1 on Linux](https://github.com/google-deepmind/mujoco/blob/4.1.0/studio/hal/window.cc)
passes an X11 window handle to Filament. Keep `FILAMENT_SUPPORTS_WAYLAND=OFF`
so Filament accepts this handle. Select SDL's X11 driver for Studio to use
XWayland and request Vulkan explicitly.

```bash
cd "$HOME/dev/mujoco"
SDL_VIDEODRIVER=x11 VK_DRIVER_FILES=/usr/share/vulkan/icd.d/nvidia_icd.json \
    ./build/bin/mujoco_studio model/plastic/torsion.xml --gfx=vulkan
```

Check the terminal for `FEngine resolved backend: Vulkan` and the expected
GPU name. The torsion example uses metallic and roughness values for physically based
shading. Substitute `model/car/car.xml` to try the vehicle controls. For the
prebuilt package, run the same command from its root with `./bin/mujoco_studio`.

`--gfx=vulkan` selects Studio's graphics API. The `render --backend=filament`
PNG sample selects OpenGL internally. An embedded C++ renderer selects Vulkan
by setting `mjrfContextConfig::graphics_api` to `mjGRAPHICS_API_VULKAN` before
calling `mjrf_createContext`. An offscreen context can leave `native_window` null.
Register the `filament:` asset provider first, as in
[`RegisterFilamentAssetProvider()`](https://github.com/google-deepmind/mujoco/blob/4.1.0/sample/render.cc).
Use `mjrf_getRendererInfo` to check for `filament` and `vulkan` at runtime.

## Link OpenKAI

`USE_MUJOCO` defaults to `OFF`. Enable it in a separate build directory to
check the library and executable without changing your usual build. Install
the [OpenKAI prerequisites](../1-setup.md) first.

```bash
cd "$HOME/dev/OpenKAI"
mkdir -p build-mujoco
cd build-mujoco
cmake ../ -G "Unix Makefiles" \
    -DCMAKE_BUILD_TYPE=Release \
    -DBUILD_EXECUTABLE=ON \
    -DUSE_MUJOCO=ON \
    -DMUJOCO_DIR="$HOME/dev/mujoco" &&
make all -j$(nproc)
```

The default source path is the sibling `mujoco` directory. Set
`-DMUJOCO_BUILD_DIR=/path/to/build` for a custom build location. OpenKAI uses
the matching static renderer libraries and copies the compiled materials and
lighting data to `assets/` next to the build outputs.

```bash
ldd -r ./libOpenKAI.so
nm --defined-only ./libOpenKAI.so | grep ' mjrf_createContext$'
ls assets/pbr.filamat assets/ibl.ktx
```

Check that `libmujoco.so.4.1.0` resolves to the custom build, with no missing
libraries or undefined symbols. The `nm` command checks the statically linked
Filament entry point. This verifies linkage only. No simulation module or
viewer starts when the option is enabled.
