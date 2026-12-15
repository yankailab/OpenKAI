# MuJoCo with Filament on Ubuntu 26.04

Use the [MuJoCo 4.1.0 Linux release](https://github.com/google-deepmind/mujoco/releases/tag/4.1.0)
for Ubuntu 26.04 LTS on x86-64. It includes MuJoCo Studio and a command-line
renderer. Both use [Filament](https://mujoco.readthedocs.io/en/stable/programming/rendering.html#filament-rendering)
for physically based rendering.

Start with the prebuilt binaries to run the car example and save a camera image.
Build from source only if you need to link the Filament renderer into a C++
application. Both setups use `$HOME/dev` alongside the OpenKAI checkout.

## Install prerequisites

Run the commands in a desktop terminal. The x86-64 binaries require an AVX-capable
CPU. Enable the Ubuntu Universe repository if APT cannot find `mesa-utils` or
the optional GCC 14 packages.

```bash
sudo apt-get update
sudo apt-get install -y ca-certificates curl file libgl1 libglx0 libx11-6 mesa-utils
```

The same MuJoCo binaries and CMake options work with or without the CUDA Toolkit.
MuJoCo runs the physics on the CPU. Filament uses the graphics driver through
OpenGL or Vulkan. OpenKAI's `USE_CUDA` option is independent of this setup.
Follow the section for your graphics driver, then check OpenGL.

### Intel or AMD without CUDA

Install the Ubuntu Mesa OpenGL drivers.

```bash
sudo apt-get install -y libgl1-mesa-dri libglx-mesa0
```

### NVIDIA with or without CUDA

If the NVIDIA desktop driver is already working, keep it. Otherwise, select the
recommended [NVIDIA driver](https://ubuntu.com/server/docs/how-to/graphics/install-nvidia-drivers/)
in **Software & Updates → Additional Drivers** and
restart Ubuntu. Check that the driver can see the GPU.

```bash
nvidia-smi
```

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

## Install the prebuilt binaries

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

## Test Filament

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

On Wayland, leave `--gfx` unset. [Studio](https://mujoco.readthedocs.io/en/stable/studio/native_viewers.html#rendering-backends)
automatically uses `opengl_headless` and displays the result in its window.
For direct presentation on X11, the default is OpenGL. To try Vulkan on X11
with a Vulkan-capable driver, run the following from the same directory.

```bash
./bin/mujoco_studio model/car/car.xml --gfx=vulkan
```

## (Optional) Build MuJoCo with Filament for C++ development

The Linux archive contains `libmujoco.so` and the Filament-enabled applications.
The native `mjrf_` rendering API lives in a [separate static library](https://github.com/google-deepmind/mujoco/blob/4.1.0/src/render/filament/CMakeLists.txt).
Build the matching MuJoCo tag to make this library and its dependencies available.

### Install build dependencies

MuJoCo uses C++20. Select GCC 14 for this build directory only, following
[MuJoCo's Linux compiler configuration](https://github.com/google-deepmind/mujoco/blob/4.1.0/.github/workflows/build_matrix.json).
The [Filament shader tools](https://github.com/google/filament/blob/1c5c51c2e40759235a9c0adc0b435d5273830773/third_party/spirv-tools/CMakeLists.txt)
use Python 3 at build time. The native simulator needs no Python runtime.

```bash
sudo apt-get install -y build-essential cmake git pkg-config gcc-14 g++-14 python3 \
    libgl1-mesa-dev libglu1-mesa-dev libegl-dev libvulkan-dev \
    libx11-dev libxcomposite-dev libxcursor-dev libxi-dev libxinerama-dev \
    libxrandr-dev libxxf86vm-dev libwayland-dev libxkbcommon-dev
```

### Configure and build

Use a separate source directory. CMake downloads the Filament revision selected
by MuJoCo and the other dependencies, so keep the network connected during
configuration. Enable the examples to build `render` alongside Studio.

```bash
mkdir -p "$HOME/dev"
cd "$HOME/dev"
git clone --depth 1 --branch 4.1.0 https://github.com/google-deepmind/mujoco.git mujoco-4.1.0-src
```

Run the following commands after the clone completes.

```bash
mkdir -p "$HOME/dev/mujoco-4.1.0-src/build"
cd "$HOME/dev/mujoco-4.1.0-src/build"

cmake ../ -G "Unix Makefiles" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_COMPILER=gcc-14 \
    -DCMAKE_CXX_COMPILER=g++-14 \
    -DCMAKE_CXX_FLAGS=-Wno-error=deprecated-declarations \
    -DCMAKE_EXE_LINKER_FLAGS=-Wl,--no-as-needed \
    -DCMAKE_INTERPROCEDURAL_OPTIMIZATION=OFF \
    -DUSE_STATIC_LIBCXX=OFF \
    -DMUJOCO_USE_FILAMENT=ON \
    -DMUJOCO_BUILD_STUDIO=ON \
    -DMUJOCO_BUILD_EXAMPLES=ON \
    -DMUJOCO_BUILD_SIMULATE=OFF \
    -DMUJOCO_BUILD_TESTS=OFF \
    -DMUJOCO_TEST_PYTHON_UTIL=OFF \
    -DFILAMENT_BUILD_TESTING=OFF &&
make all -j$(nproc)
```

If the compiler runs out of memory, resume with `make all -j4` in the same directory.

### Check the source build

```bash
cd "$HOME/dev/mujoco-4.1.0-src/build"
ls lib/libmujoco.so lib/libmujoco_filament.a bin/assets/ibl.ktx
./bin/render ../model/car/car.xml car.png --backend=filament \
    --width=1280 --height=720 --distance=0.65 --lookat=0,0,0.03
./bin/mujoco_studio ../model/car/car.xml
```

Keep the source and build directories. The [C++ sample](https://github.com/google-deepmind/mujoco/blob/4.1.0/sample/CMakeLists.txt)
links `mujoco::mujoco` and `mujoco::filament` in the same CMake build and copies
the compiled materials and lighting data to `bin/assets/`. MuJoCo 4.1.0's
installed CMake package exports the core library only. A separate project using
`find_package(mujoco)` alone will lack the `mujoco::filament` target.
