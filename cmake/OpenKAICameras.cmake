if(USE_ORBBEC)
  openkai_clone(OrbbecSDK_v2 https://github.com/orbbec/OrbbecSDK_v2.git)
  openkai_build(OrbbecSDK_v2 ARGS
    -DOB_BUILD_DOCS=OFF -DOB_BUILD_TOOLS=ON -DOB_INSTALL_EXAMPLES_SOURCE=OFF)
  set(OrbbecSDK_DIR "${OPENKAI_PREFIX}/lib")
  find_package(OrbbecSDK REQUIRED CONFIG NO_DEFAULT_PATH)
  add_definitions(-DUSE_ORBBEC)
  list(APPEND OpenKAI_lib ob::OrbbecSDK)
endif()

if(USE_REALSENSE)
  openkai_clone(librealsense https://github.com/realsenseai/librealsense.git TAG v2.58.4)
  # Keep SDK downloads shallow and skip the upstream system ldconfig step.
  openkai_patch(librealsense librealsense-local-install.patch)
  # The standalone viewer installs presets into the user's Documents folder.
  openkai_build(librealsense ARGS
    -DBUILD_EXAMPLES=OFF -DBUILD_GRAPHICAL_EXAMPLES=OFF -DBUILD_GLSL_EXTENSIONS=OFF
    -DBUILD_TOOLS=OFF -DCHECK_FOR_UPDATES=OFF
    -DFORCE_LIBUVC=ON -DFORCE_RSUSB_BACKEND=ON -DBUILD_WITH_TM2=ON
    -DBUILD_WITH_CUDA=${USE_CUDA} -DIMPORT_DEPTH_CAM_FW=ON)
  set(realsense2_DIR "${OPENKAI_PREFIX}/lib/cmake/realsense2")
  find_package(realsense2 2.58.4 EXACT REQUIRED CONFIG NO_DEFAULT_PATH)
  add_definitions(-DUSE_REALSENSE)
  list(APPEND OpenKAI_lib realsense2::realsense2)
endif()

# These repositories distribute ready-to-link Linux SDKs.
if(USE_SCEPTER_SDK)
  openkai_clone(ScepterSDK https://github.com/ScepterSW/ScepterSDK.git)
  if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm64|ARM64)")
    set(scepter_platform AArch64)
  else()
    set(scepter_platform Ubuntu)
  endif()
  set(scepter "${OPENKAI_3RDPARTY}/ScepterSDK/BaseSDK/${scepter_platform}")
  add_definitions(-DUSE_SCEPTER_SDK)
  list(APPEND OpenKAI_install_rpath "${scepter}/Lib")
  list(APPEND OpenKAI_include "${scepter}/Include")
  list(APPEND OpenKAI_lib "${scepter}/Lib/libScepter_api.so")
endif()

if(USE_XDYNAMICS)
  string(TOLOWER "${CMAKE_SYSTEM_PROCESSOR}" xdyn_processor)
  if(xdyn_processor MATCHES "^(aarch64|arm64)$")
    set(xdyn_platform arm64/xdyn_streamer_SDK_ARM64_V3.4.3.8)
  elseif(xdyn_processor MATCHES "^(x86_64|amd64)$")
    set(xdyn_platform linux/xdyn_streamer_SDK_linux_V3.4.3.8)
  else()
    message(FATAL_ERROR "OpenKAI_exm provides XDynamics SDK binaries for x86-64 and ARM64 only (target ${CMAKE_SYSTEM_PROCESSOR}).")
  endif()
  openkai_clone(OpenKAI_exm https://github.com/yankailab/OpenKAI_exm.git)
  set(xdyn "${OPENKAI_3RDPARTY}/OpenKAI_exm/XDynamics_SDK/${xdyn_platform}")
  add_definitions(-DUSE_XDYNAMICS)
  list(APPEND OpenKAI_install_rpath "${xdyn}/lib")
  list(APPEND OpenKAI_include "${xdyn}/include")
  list(APPEND OpenKAI_lib "${xdyn}/lib/libxdyn_streamer.so" "${xdyn}/lib/libxdyn_rgbd.so")
endif()
