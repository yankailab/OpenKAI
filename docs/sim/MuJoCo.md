# MuJoCo with Filament on Ubuntu 26.04

Use the [MuJoCo 4.1.0 Linux release](https://github.com/google-deepmind/mujoco/releases/tag/4.1.0)
for Ubuntu 26.04 LTS on x86-64. It includes MuJoCo Studio and a command-line
renderer. Both use [Filament](https://mujoco.readthedocs.io/en/stable/programming/rendering.html#filament-rendering)
for physically based rendering.

For **OpenKAI embedding**, install the prerequisites and go directly to
[Build MuJoCo with Filament](#build-mujoco-with-filament). CMake fetches the
source and builds MuJoCo in OpenKAI's `3rdparty/` tree. The standalone
archive is optional for trying Studio or rendering a PNG.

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

Install the [OpenKAI prerequisites](../1-setup.md) and run from the OpenKAI
repository root.

```bash
cmake -S . -B build-mujoco -DCMAKE_BUILD_TYPE=Release \
    -DBUILD_EXECUTABLE=ON -DUSE_MUJOCO=ON
cmake --build build-mujoco --parallel 4
```

CMake clones the `4.1.0` tag into `3rdparty/mujoco` and builds it under
`3rdparty/build/mujoco`. Keep network access available while MuJoCo fetches
its Filament revision and other dependencies. The Release build includes
Studio and the `render` sample, enables Vulkan and disables native Wayland.
The compiler and linker settings are in `cmake/OpenKAIMuJoCo.cmake`.
Reduce `OPENKAI_JOBS` if Filament compilation exhausts memory.

### Check the source build

```bash
ls 3rdparty/build/mujoco/lib/{libmujoco.so,libmujoco_filament.a,libbluevk.a}
ls 3rdparty/build/mujoco/bin/{assets/ibl.ktx,assets/pbr.filamat,mujoco_studio,render}
```

MuJoCo's installed package exports only the physics library. OpenKAI links
the matching static renderer archives from the build tree and copies the
compiled lighting data and materials into `build-mujoco/assets/`.

### Use Vulkan on a Wayland desktop

Stay in the Wayland session. [Studio 4.1 on Linux](https://github.com/google-deepmind/mujoco/blob/4.1.0/studio/hal/window.cc)
passes an X11 window handle to Filament. Keep `FILAMENT_SUPPORTS_WAYLAND=OFF`
so Filament accepts this handle. Select SDL's X11 driver for Studio to use
XWayland and request Vulkan explicitly.

```bash
cd 3rdparty/mujoco
SDL_VIDEODRIVER=x11 VK_DRIVER_FILES=/usr/share/vulkan/icd.d/nvidia_icd.json \
    ../build/mujoco/bin/mujoco_studio model/plastic/torsion.xml --gfx=vulkan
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

## Check OpenKAI linkage

From the OpenKAI repository root, check the build outputs.

```bash
cd build-mujoco
ldd -r ./libOpenKAI.so
nm --defined-only ./libOpenKAI.so | grep ' mjrf_createContext$'
ls assets/pbr.filamat assets/ibl.ktx
```

Check that `libmujoco.so.4.1.0` resolves to the custom build, with no missing
libraries or undefined symbols. The `nm` command checks the statically linked
Filament entry point. This verifies linkage only. No simulation module or
viewer starts when the option is enabled.
