#!/usr/bin/env bash
# Install native OpenKAI build prerequisites independently of CMake.
set -euo pipefail

check=false
all=false
help=false
install_options=(--no-install-recommends --no-remove)
declare -A requested=()
for arg in "$@"; do
    case "$arg" in
        -h|--help) help=true ;;
        --check) check=true ;;
        --all) all=true ;;
        -y|--yes) install_options+=(--yes) ;;
        --*) requested["$arg"]=1 ;;
        *) printf 'Unknown option %s. Try --help.\n' "$arg" >&2; exit 2 ;;
    esac
done

arch=
if "$help"; then
    cat <<'EOF'
Usage: ./okApt.sh [--check] [-y|--yes] [--all | GROUP ...]
Install base packages and any selected groups for the native host.
  --check            List missing packages without sudo or apt (exit 1 if missing)
  --all              Include every package group for this host
  -y, --yes          Accept apt's installation prompt
  -h, --help         Show this help

Package groups may be combined, e.g. ./okApt.sh --opencv --glim
EOF
else
    if [[ ! -r /etc/os-release ]] || ! command -v dpkg >/dev/null || ! command -v dpkg-query >/dev/null; then
        echo "OpenKAI's apt installer requires a Debian-based system with dpkg." >&2
        exit 2
    fi
    # shellcheck source=/dev/null
    source /etc/os-release
    case " $ID ${ID_LIKE:-} " in
        *" debian "*|*" ubuntu "*|*" raspbian "*) ;;
        *) printf 'Unsupported distribution %s. Install prerequisites manually.\n' "$ID" >&2; exit 2 ;;
    esac
    arch=$(dpkg --print-architecture)
    printf 'OpenKAI packages for %s (%s)\n' "${PRETTY_NAME:-$ID}" "$arch"
fi

packages=(
    build-essential cmake cmake-curses-gui git ca-certificates ninja-build pkg-config
    uuid-dev libncurses-dev curl libssl-dev libuvc-dev libusb-1.0-0-dev
    libunwind-dev libgoogle-glog-dev libevent-dev gsl-bin libgsl-dev
)

# Keep the flag, its help text and package list together. Only these lists
# can supply package names to apt-get.
group() {
    local flag=$1 description=$2
    shift 2
    if "$help"; then
        printf '  %-18s %s\n' "$flag" "$description"
    elif "$all" || [[ -n ${requested[$flag]+set} ]]; then
        packages+=("$@")
        unset 'requested[$flag]'
    fi
}

boost=(libboost-dev libboost-system-dev libboost-thread-dev libboost-filesystem-dev)
autotools=(autoconf automake libtool)
video=(
    libgstreamer1.0-dev libgstreamer-plugins-base1.0-dev gstreamer1.0-plugins-base
    gstreamer1.0-plugins-good gstreamer1.0-plugins-bad gstreamer1.0-plugins-ugly
    gstreamer1.0-libav gstreamer1.0-tools gstreamer1.0-alsa libv4l-dev v4l-utils
    libjpeg-dev libpng-dev libtiff-dev libavcodec-dev libavformat-dev libavutil-dev
    libswscale-dev libxvidcore-dev x264
)
desktop=(libgtk-3-dev gstreamer1.0-x gstreamer1.0-gtk3)
case "$arch" in
    arm*)
        opencv_platform=()
        open3d_platform=(libglew-dev libglfw3-dev libosmesa6-dev libxkbcommon-dev) ;;
    *)
        opencv_platform=("${desktop[@]}" libtbb-dev)
        open3d_platform=(nasm) ;;
esac

group --boost "Networking, Universe, WebSockets and samples" "${boost[@]}"
group --modbus "USE_LIBMODBUS" "${autotools[@]}"
group --m4ri "USE_M4RI" "${autotools[@]}" libpng-dev
group --gphoto2 "USE_GPHOTO2" "${autotools[@]}" libltdl-dev libexif-dev udev libpopt-dev \
    libudev-dev autopoint gettext wget
group --realsense "USE_REALSENSE" libusb-dev libudev-dev
group --exif "JPEG metadata editing" libimage-exiftool-perl
group --video "Video I/O, codecs and GStreamer" "${video[@]}"
group --desktop "GTK windows and desktop video sinks" "${desktop[@]}"
group --opencv "USE_OPENCV or USE_OPENCV_CONTRIB, including video" "${video[@]}" \
    "${opencv_platform[@]}" libprotobuf-dev protobuf-compiler libwebp-dev zlib1g-dev
group --onnxruntime "Tools to download and extract the ONNX Runtime archive" wget tar
group --opencl "USE_OPENCL headers, loader and clinfo" ocl-icd-opencl-dev clinfo
group --imgui "USE_IMGUI with GLFW and OpenGL" "${boost[@]}" libglfw3-dev libgl1-mesa-dev libglew-dev
group --imgui-sdl2 "USE_IMGUI with SDL2 and OpenGL ES" "${boost[@]}" libsdl2-dev libgles-dev
group --glim "USE_GLIM with WITH_SLAM" "${boost[@]}" libomp-dev libmetis-dev libfmt-dev \
    libspdlog-dev libboost-serialization-dev libboost-program-options-dev libboost-date-time-dev \
    libboost-timer-dev libboost-chrono-dev libboost-regex-dev libboost-random-dev libboost-graph-dev
group --open3d "USE_OPEN3D with WITH_UNIVERSE" "${boost[@]}" "${open3d_platform[@]}" \
    libjsoncpp-dev gfortran libfmt-dev xorg-dev libglu1-mesa-dev libxcb-shm0 \
    python3 python3-pip libc++-dev libc++abi-dev
group --pcl "USE_PCL" libpcl-dev
group --mujoco "USE_MUJOCO with Filament" file libgl1 libglx0 libx11-6 mesa-utils libvulkan1 \
    vulkan-tools python3 libgl1-mesa-dev libglu1-mesa-dev libegl-dev libvulkan-dev libx11-dev \
    libxcb1-dev libxcomposite-dev libxcursor-dev libxi-dev libxinerama-dev libxrandr-dev \
    libxxf86vm-dev libwayland-dev libxkbcommon-dev

# Debian has no separate good plugin headers. Ubuntu moved them to extra in 26.04.
gst_headers=()
if ! "$help" && [[ $ID == ubuntu ]]; then
    if (( ${VERSION_ID%%.*} >= 26 )); then
        gst_headers=(libgstreamer-plugins-extra1.0-dev)
    else
        gst_headers=(libgstreamer-plugins-good1.0-dev)
    fi
fi
group --jetson-inference "USE_JETSON_INFERENCE (install JetPack separately)" \
    libpython3-dev python3-numpy libglew-dev libglu1-mesa-dev gstreamer1.0-libav \
    gstreamer1.0-nice libgstreamer1.0-dev libgstrtspserver-1.0-dev \
    libgstreamer-plugins-base1.0-dev "${gst_headers[@]}" libgstreamer-plugins-bad1.0-dev \
    libglib2.0-dev libsoup2.4-dev libjson-glib-dev

if "$help"; then
    exit 0
fi
if (( ${#requested[@]} )); then
    printf 'Unknown option %s. Try --help.\n' "${!requested[@]}" >&2
    exit 2
fi

# Query once. Count native and architecture-independent packages, including
# virtual packages such as libboost-system-dev provided by newer libboost-dev.
records=$(dpkg-query -W -f='${Package} ${Architecture} ${db:Status-Status} ${Provides}\n')
declare -A present=()
while read -r name platform status provides; do
    [[ $status == installed && ( $platform == "$arch" || $platform == all ) ]] || continue
    present[$name]=1
    IFS=, read -ra aliases <<< "$provides"
    for alias in "${aliases[@]}"; do
        alias=${alias# }
        present[${alias%% *}]=1
    done
done <<< "$records"

missing=()
for name in "${packages[@]}"; do
    if [[ -z ${present[$name]+set} ]]; then
        missing+=("$name")
        present[$name]=1
    fi
done
if (( ! ${#missing[@]} )); then
    echo 'All selected packages are installed.'
    exit 0
fi
printf 'Missing packages (%d)\n' "${#missing[@]}"
printf '  %s\n' "${missing[@]}"
if "$check"; then
    exit 1
fi

if ! command -v apt-get >/dev/null; then
    echo 'Install the listed packages manually. This host has no apt-get.' >&2
    exit 2
fi
apt_command=(apt-get)
if (( EUID != 0 )); then
    if ! command -v sudo >/dev/null; then
        echo 'sudo is unavailable. Ask an administrator to install the listed packages.' >&2
        exit 2
    fi
    apt_command=(sudo apt-get)
fi
"${apt_command[@]}" update
"${apt_command[@]}" install "${install_options[@]}" "${missing[@]}"
