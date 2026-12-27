if(CMAKE_VERSION VERSION_LESS 3.24)
  message(FATAL_ERROR "USE_OPEN3D requires CMake 3.24 or newer for Open3D v0.19.0")
endif()

openkai_clone(Open3D https://github.com/isl-org/Open3D.git TAG v0.19.0 RECURSIVE)

if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(arm|aarch64|ARM)")
  # The bundled GLEW headers undefine macros that OSMesa needs.
  openkai_patch(Open3D Open3D-osmesa.patch)
  set(_open3d_platform
    -DBUILD_GUI=OFF
    -DBUILD_WEBRTC=OFF
    -DWITH_SIMD=OFF
    -DENABLE_HEADLESS_RENDERING=ON
    -DUSE_SYSTEM_GLEW=OFF
    -DUSE_SYSTEM_GLFW=OFF
    -DWITH_IPP=OFF)
else()
  set(_open3d_platform
    -DBUILD_FILAMENT_FROM_SOURCE=OFF
    -DBUILD_GUI=ON
    -DBUILD_WEBRTC=ON
    -DWITH_SIMD=ON)
endif()

openkai_build(Open3D ARGS
  -DGLIBCXX_USE_CXX11_ABI=ON
  -DUSE_SYSTEM_EIGEN3=ON
  "-DEigen3_DIR=${Eigen3_DIR}"
  -DBUILD_CUDA_MODULE=OFF
  -DBUILD_EXAMPLES=OFF
  -DBUILD_PYTHON_MODULE=OFF
  -DBUILD_SHARED_LIBS=ON
  -DBUILD_TENSORFLOW_OPS=OFF
  -DBUILD_UNIT_TESTS=OFF
  -DDEVELOPER_BUILD=OFF
  ${_open3d_platform})
