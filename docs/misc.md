# Optional hardware SDKs and system tools

## Jetson Inference

Use a JetPack environment with CUDA, cuDNN and TensorRT development files
for your Jetson. Install the [OpenKAI prerequisites](1-setup.md) and the
Jetson Inference packages first. CMake skips the upstream interactive
installer, which would otherwise run apt and pip.

```bash
sudo apt-get -y install libpython3-dev python3-numpy
sudo apt-get -y install --no-install-recommends libglew-dev libglu1-mesa-dev \
    gstreamer1.0-libav gstreamer1.0-nice libgstreamer1.0-dev libgstrtspserver-1.0-dev \
    libgstreamer-plugins-base1.0-dev libgstreamer-plugins-good1.0-dev \
    libgstreamer-plugins-bad1.0-dev libglib2.0-dev libsoup2.4-dev libjson-glib-dev
```

From the OpenKAI build directory, enable the C++ libraries with

```bash
cmake .. -DUSE_JETSON_INFERENCE=ON
cmake --build . --parallel
```

CMake fetches `jetson-inference` and its submodules under `3rdparty/`.
It links the Release builds of `jetson-inference` and `jetson-utils`
directly from the build tree. Model downloads and Python bindings are
outside the OpenKAI build.

## xArm and Dynamixel

Select the SDKs you need when configuring OpenKAI. For example, to build
the `_xArm` actuator and link the Dynamixel C++ SDK, run

```bash
cmake .. -DWITH_ACTUATOR=ON -DUSE_XARM=ON -DUSE_DYNAMIXEL=ON
cmake --build . --parallel
```

`USE_XARM` fetches `xArm-CPLUS-SDK`. `USE_DYNAMIXEL` builds the standalone
C++ project in `DynamixelSDK/c++`, which selects the target architecture
without a manual Makefile edit on Jetson or Raspberry Pi. Both SDKs
install locally under `3rdparty/install/`.

## Other optional tools

### SSH
```bash
sudo apt-get install openssh-server -y
sudo systemctl start ssh
sudo systemctl enable ssh
sudo systemctl status ssh
```

### OpenConnect
```bash
sudo apt-get install openconnect
#sudo apt install network-manager-openconnect-gnome
sudo openconnect -u username -b server.com
ip a
```

### Numerical libraries
```bash
sudo apt-get -y install libqhull-dev qhull-bin gfortran libblas-dev liblapack-dev liblapacke-dev liblapack3 libatlas-base-dev libopenblas-base libopenblas-dev libflann-dev libproj-dev
```

### Graph plotting
```bash
sudo apt-get -y install libmgl-dev
```

### Python and CloudCompare
```bash
sudo apt-get -y install python3 python3-pip python3-dev
pip install --upgrade google-api-python-client google-auth-httplib2 google-auth-oauthlib
snap install cloudcompare
```
