openkai_clone(opencv https://github.com/opencv/opencv.git TAG 5.0.0)

# OpenCV 5's CUDA modules (including cudev) live in opencv_contrib.
set(_opencv_extra_modules "")
if(USE_OPENCV_CONTRIB OR USE_CUDA)
  openkai_clone(opencv_contrib https://github.com/opencv/opencv_contrib.git TAG 5.0.0)
  set(_opencv_extra_modules "${OPENKAI_3RDPARTY}/opencv_contrib/modules")
endif()

set(_opencv_desktop ON)
if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(arm|aarch64|ARM)")
  set(_opencv_desktop OFF)
endif()

# Convert OpenKAI's compute capability (e.g. 86) to OpenCV's spelling (8.6).
set(_opencv_cuda_arch "")
if(USE_CUDA)
  string(REGEX REPLACE "^([0-9]+)([0-9])$" "\\1.\\2" _opencv_cuda_arch "${CUDA_ARCH}")
endif()

# Reprobe pkg-config when a previously configured build gains local gPhoto2.
if(USE_GPHOTO2)
  set(_opencv_gphoto_args "-UGPHOTO2_*" "-Upkgcfg_lib_GPHOTO2_*")
endif()

# Pass empty paths/architectures too, so turning options off clears the cache.
openkai_build(opencv ARGS
  ${_opencv_gphoto_args}
  "-DOPENCV_EXTRA_MODULES_PATH:PATH=${_opencv_extra_modules}"
  -DWITH_CUDA=${USE_CUDA}
  -DCUDA_FAST_MATH=${USE_CUDA}
  "-DCUDA_ARCH_BIN:STRING=${_opencv_cuda_arch}"
  "-DCUDA_ARCH_PTX:STRING=${_opencv_cuda_arch}"
  -DBUILD_CUDA_STUBS=OFF
  -DBUILD_DOCS=OFF
  -DBUILD_EXAMPLES=OFF
  -DBUILD_IPP_IW=OFF
  -DBUILD_ITT=OFF
  -DBUILD_JASPER=OFF
  -DBUILD_JAVA=OFF
  -DBUILD_JPEG=OFF
  -DBUILD_OPENEXR=OFF
  -DBUILD_PACKAGE=ON
  -DBUILD_PERF_TESTS=OFF
  -DBUILD_PNG=OFF
  -DBUILD_PROTOBUF=ON
  -DBUILD_SHARED_LIBS=ON
  -DBUILD_TBB=OFF
  -DBUILD_TESTS=OFF
  -DBUILD_TIFF=OFF
  -DBUILD_WEBP=OFF
  -DBUILD_WITH_DEBUG_INFO=OFF
  -DBUILD_WITH_DYNAMIC_IPP=OFF
  -DBUILD_ZLIB=OFF
  -DBUILD_opencv_java_bindings_generator=OFF
  -DBUILD_opencv_js=OFF
  -DBUILD_opencv_js_bindings_generator=OFF
  -DBUILD_opencv_objc_bindings_generator=OFF
  -DBUILD_opencv_python_bindings_generator=OFF
  -DBUILD_opencv_python_tests=OFF
  -DENABLE_BUILD_HARDENING=OFF
  -DENABLE_FAST_MATH=ON
  -DENABLE_PRECOMPILED_HEADERS=OFF
  -DOPENCV_GAPI_GSTREAMER=ON
  -DPROTOBUF_UPDATE_FILES=OFF
  -DWITH_1394=OFF
  -DWITH_ARAVIS=OFF
  -DWITH_CLP=OFF
  -DWITH_EIGEN=ON
  "-DEigen3_DIR=${Eigen3_DIR}"
  -DWITH_FFMPEG=ON
  -DWITH_FREETYPE=OFF
  -DWITH_GDAL=OFF
  -DWITH_GDCM=OFF
  # Recheck pkg-config when a later configuration enables USE_GPHOTO2.
  "-U*GPHOTO2*"
  -DWITH_GPHOTO2=ON
  -DWITH_GSTREAMER=ON
  -DWITH_GTK=${_opencv_desktop}
  -DWITH_GTK_2_X=OFF
  -DWITH_HPX=OFF
  -DWITH_IPP=${_opencv_desktop}
  -DWITH_ITT=${_opencv_desktop}
  -DWITH_JASPER=ON
  -DWITH_JPEG=ON
  -DWITH_LAPACK=ON
  -DWITH_LIBREALSENSE=OFF
  -DWITH_MATLAB=OFF
  -DWITH_MFX=OFF
  -DWITH_OPENCL=ON
  -DWITH_OPENCLAMDBLAS=ON
  -DWITH_OPENCLAMDFFT=ON
  -DWITH_OPENCL_SVM=OFF
  -DWITH_OPENEXR=ON
  -DWITH_OPENGL=ON
  -DWITH_OPENMP=OFF
  -DWITH_OPENNI=OFF
  -DWITH_OPENNI2=OFF
  -DWITH_OPENVINO=OFF
  -DWITH_PNG=ON
  -DWITH_PROTOBUF=ON
  -DWITH_PTHREADS_PF=ON
  -DWITH_PVAPI=OFF
  -DWITH_QT=OFF
  -DWITH_TBB=${_opencv_desktop}
  -DWITH_TIFF=ON
  -DWITH_V4L=ON
  -DWITH_VA=OFF
  -DWITH_VA_INTEL=OFF
  -DWITH_VTK=${_opencv_desktop}
  -DWITH_WEBP=ON
  -DWITH_XIMEA=OFF
  -DWITH_XINE=OFF)
