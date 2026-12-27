# OpenCV

Install the [OpenKAI prerequisites](1-setup.md), including the video packages
for GStreamer and the desktop packages for GTK windows. Also run

```bash
sudo apt-get -y install libprotobuf-dev protobuf-compiler libgoogle-glog-dev
```

## Build with OpenCV

From the OpenKAI repository root, enable OpenCV and the vision modules.

```bash
mkdir -p build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release -DUSE_OPENCV=ON -DWITH_VISION=ON
cmake --build . --parallel 4
```

CMake checks out OpenCV `5.0.0` in `3rdparty/opencv`, builds the shared
libraries in Release mode against OpenKAI's local Eigen 5 and links them
from `3rdparty/install`. The first configuration can take several minutes.

| Additional OpenKAI options | Effect |
| --- | --- |
| `-DUSE_OPENCV_CONTRIB=ON` | Builds the matching `opencv_contrib` tag for background segmentation, tracking and extended object detection. |
| `-DWITH_DETECTOR=ON` | Enables detector modules. Add contrib for ArUco and the single-object tracker. |
| `-DUSE_CUDA=ON -DCUDA_ARCH=86` | Builds the CUDA modules from contrib. Install the CUDA toolkit first. Use the compute capability of the target GPU without the decimal point. |
| `-DUSE_GPHOTO2=ON` | Builds the local gPhoto2 dependencies before configuring OpenCV. |

## Platform defaults

The desktop build requests GTK, IPP, ITT, TBB and VTK. CMake disables those
features on ARM, including Jetson and Raspberry Pi. Both profiles request
FFmpeg, GStreamer, OpenCL and V4L. OpenCV's configuration summary shows which
backends it detected. The complete settings are in `cmake/OpenKAIOpenCV.cmake`.
